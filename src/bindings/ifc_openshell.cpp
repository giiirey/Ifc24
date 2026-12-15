#include "ifc_openshell.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <memory>
#include <sstream>
#include <iostream>
#include <array>
#include <map>
#include <algorithm>
#include <cmath>
#include <cctype>

#ifdef IFC_OPENSHELL_AVAILABLE
#include <ifcparse/IfcFile.h>
#include <ifcparse/IfcLogger.h>
#include <ifcgeom/Iterator.h>
#include <ifcgeom/IfcGeomElement.h>
#include <ifcgeom/IfcGeomRepresentation.h>
#include <ifcgeom/kernels/opencascade/OpenCascadeKernel.h>
#endif

struct IfcModel {
#ifdef IFC_OPENSHELL_AVAILABLE
    std::unique_ptr<IfcParse::IfcFile> file;
#endif
    bool initialized = false;
};

extern "C" {

IfcModelHandle ifc_open(const char* path) {
#ifdef IFC_OPENSHELL_AVAILABLE
    try {
        IfcModel* model = new IfcModel();
        model->file = std::make_unique<IfcParse::IfcFile>();

        if (!model->file->initialize(path)) {
            std::cerr << "[IFC] Failed to open file: " << path << std::endl;
            delete model;
            return nullptr;
        }

        model->initialized = true;
        return static_cast<void*>(model);
    } catch (const std::exception& e) {
        std::cerr << "[IFC] Exception opening file: " << e.what() << std::endl;
        return nullptr;
    }
#else
    (void)path;
    IfcModel* model = new IfcModel();
    model->initialized = true;
    return static_cast<void*>(model);
#endif
}

void ifc_close(IfcModelHandle handle) {
    if (handle) {
        IfcModel* model = static_cast<IfcModel*>(handle);
        delete model;
    }
}

int32_t ifc_entity_count(IfcModelHandle handle) {
#ifdef IFC_OPENSHELL_AVAILABLE
    if (!handle) return 0;
    IfcModel* model = static_cast<IfcModel*>(handle);
    if (!model->initialized || !model->file) return 0;

    try {
        auto products = model->file->instances_by_type("IfcProduct");
        return products ? products->size() : 0;
    } catch (...) {
        return 0;
    }
#else
    (void)handle;
    return 0;
#endif
}

int ifc_get_entities_chunk(IfcModelHandle handle, int start, int count, void* output_buffer, int buffer_size) {
    (void)handle;
    (void)start;
    (void)count;
    (void)output_buffer;
    (void)buffer_size;
    return 0;
}

const char* ifc_entity_type(IfcModelHandle handle, IfcEntityId id) {
    static thread_local std::string result;
#ifdef IFC_OPENSHELL_AVAILABLE
    if (!handle) {
        result = "Unknown";
        return result.c_str();
    }

    IfcModel* model = static_cast<IfcModel*>(handle);
    try {
        auto entity = model->file->instance_by_id(id);
        if (entity) {
            result = entity->declaration().name();
            return result.c_str();
        }
    } catch (...) {}
#else
    (void)handle;
    (void)id;
#endif

    result = "Unknown";
    return result.c_str();
}

const char* ifc_entity_name(IfcModelHandle handle, IfcEntityId id) {
    static thread_local std::string name;
#ifdef IFC_OPENSHELL_AVAILABLE
    IfcModel* model = static_cast<IfcModel*>(handle);
    try {
        auto entity = model->file->instance_by_id(id);
        if (entity) {
            auto* base_entity = entity->as<IfcUtil::IfcBaseEntity>();
            if (base_entity) {
                name = base_entity->get_value<std::string>("Name", "");
                return name.c_str();
            }
        }
    } catch (...) {}
#else
    (void)handle;
    (void)id;
#endif
    name = "";
    return name.c_str();
}

#ifdef IFC_OPENSHELL_AVAILABLE
namespace {
// Convert an IfcParse AttributeValue (typed / select value) into a display string.
std::string argument_to_display_string(const AttributeValue& value) {
    if (value.isNull()) {
        return "";
    }
    std::string str_value;
    auto type = value.type();
    switch (type) {
        case IfcUtil::Argument_INT:
            str_value = std::to_string((int)value);
            break;
        case IfcUtil::Argument_DOUBLE: {
            double d = (double)value;
            str_value = std::to_string(d);
            break;
        }
        case IfcUtil::Argument_STRING:
            str_value = (std::string)value;
            break;
        case IfcUtil::Argument_BOOL:
            str_value = (bool)value ? "true" : "false";
            break;
        case IfcUtil::Argument_LOGICAL: {
            boost::logic::tribool tb = (boost::logic::tribool)value;
            if (tb == true) {
                str_value = "true";
            } else if (tb == false) {
                str_value = "false";
            } else {
                str_value = "unknown";
            }
            break;
        }
        case IfcUtil::Argument_ENTITY_INSTANCE: {
            auto* ref = (IfcUtil::IfcBaseClass*)value;
            if (ref) {
                str_value = "#" + std::to_string(ref->id());
            }
            break;
        }
        case IfcUtil::Argument_AGGREGATE_OF_INT: {
            auto vec = (std::vector<int>)value;
            str_value = "(";
            for (size_t j = 0; j < vec.size(); j++) {
                if (j > 0) str_value += ",";
                str_value += std::to_string(vec[j]);
            }
            str_value += ")";
            break;
        }
        case IfcUtil::Argument_AGGREGATE_OF_DOUBLE: {
            auto vec = (std::vector<double>)value;
            str_value = "(";
            for (size_t j = 0; j < vec.size(); j++) {
                if (j > 0) str_value += ",";
                str_value += std::to_string(vec[j]);
            }
            str_value += ")";
            break;
        }
        case IfcUtil::Argument_AGGREGATE_OF_STRING: {
            auto vec = (std::vector<std::string>)value;
            str_value = "(";
            for (size_t j = 0; j < vec.size(); j++) {
                if (j > 0) str_value += ",";
                str_value += vec[j];
            }
            str_value += ")";
            break;
        }
        case IfcUtil::Argument_AGGREGATE_OF_ENTITY_INSTANCE: {
            auto agg = (boost::shared_ptr<aggregate_of_instance>)value;
            str_value = "(";
            if (agg) {
                bool first = true;
                for (auto it = agg->begin(); it != agg->end(); ++it) {
                    if (!first) str_value += ",";
                    first = false;
                    if (*it) {
                        str_value += "#" + std::to_string((*it)->id());
                    }
                }
            }
            str_value += ")";
            break;
        }
        case IfcUtil::Argument_AGGREGATE_OF_AGGREGATE_OF_INT: {
            auto vec = (std::vector<std::vector<int>>)value;
            str_value = "(";
            for (size_t j = 0; j < vec.size(); j++) {
                if (j > 0) str_value += ",";
                str_value += "(";
                for (size_t k = 0; k < vec[j].size(); k++) {
                    if (k > 0) str_value += ",";
                    str_value += std::to_string(vec[j][k]);
                }
                str_value += ")";
            }
            str_value += ")";
            break;
        }
        case IfcUtil::Argument_AGGREGATE_OF_AGGREGATE_OF_DOUBLE: {
            auto vec = (std::vector<std::vector<double>>)value;
            str_value = "(";
            for (size_t j = 0; j < vec.size(); j++) {
                if (j > 0) str_value += ",";
                str_value += "(";
                for (size_t k = 0; k < vec[j].size(); k++) {
                    if (k > 0) str_value += ",";
                    str_value += std::to_string(vec[j][k]);
                }
                str_value += ")";
            }
            str_value += ")";
            break;
        }
        case IfcUtil::Argument_AGGREGATE_OF_AGGREGATE_OF_ENTITY_INSTANCE: {
            auto agg = (boost::shared_ptr<aggregate_of_aggregate_of_instance>)value;
            str_value = "(";
            if (agg) {
                bool first_group = true;
                for (auto outer_it = agg->begin(); outer_it != agg->end(); ++outer_it) {
                    const auto& inner = *outer_it;
                    if (!first_group) str_value += ",";
                    first_group = false;
                    str_value += "(";
                    for (size_t k = 0; k < inner.size(); k++) {
                        if (k > 0) str_value += ",";
                        if (inner[k]) {
                            str_value += "#" + std::to_string(inner[k]->id());
                        }
                    }
                    str_value += ")";
                }
            }
            str_value += ")";
            break;
        }
        case IfcUtil::Argument_ENUMERATION: {
            auto enum_ref = (EnumerationReference)value;
            str_value = enum_ref.value();
            break;
        }
        default:
            str_value = "";
            break;
    }
    return str_value;
}

// True when the referenced entity is an IFC "measure" type (IfcBoolean,
// IfcReal, IfcLengthMeasure, ...) whose scalar payload lives in `Value`.
bool is_measure_entity(IfcUtil::IfcBaseClass* ref) {
    if (!ref) return false;
    const std::string& name = ref->declaration().name();
    return name.find("Measure") != std::string::npos
        || name == "IfcBoolean" || name == "IfcInteger" || name == "IfcReal"
        || name == "IfcLabel" || name == "IfcText" || name == "IfcIdentifier"
        || name.find("IfcTime") == 0;
}

// Resolve a measure entity reference to the string of its scalar value.
bool resolve_measure_value(IfcUtil::IfcBaseClass* ref, std::string& out) {
    if (!is_measure_entity(ref)) return false;
    try {
        // Measure types have a single parameter, Value, at index 0.
        AttributeValue v = ref->get_attribute_value(0);
        if (v.isNull()) return false;
        out = argument_to_display_string(v);
        return true;
    } catch (...) {
        return false;
    }
}

// Display string for a property value: resolves measure entity references
// (e.g. IfcBoolean(.T.)) to their scalar value, otherwise falls back to the
// generic Argument rendering.
std::string property_value_to_display(const AttributeValue& value) {
    if (value.type() == IfcUtil::Argument_ENTITY_INSTANCE) {
        auto* ref = (IfcUtil::IfcBaseClass*)value;
        if (ref) {
            std::string resolved;
            if (resolve_measure_value(ref, resolved)) return resolved;
            return "#" + std::to_string(ref->id());
        }
        return "";
    }
    return argument_to_display_string(value);
}

// Resolve a quantity entity (IfcPropertyQuantity, IfcQuantityLength,
// IfcQuantityArea, ...) to the display string of its scalar value.
// Each IfcQuantity* subtype stores its value under a differently named
// attribute (LengthValue, AreaValue, NominalValue, ...), so scan the
// attributes and take the first numeric or measure-reference value;
// Name/Description are strings and Unit is an IfcUnit reference, so
// both are skipped.
bool quantity_to_display(IfcUtil::IfcBaseEntity* q_entity, std::string& out) {
    const IfcParse::entity* ent_decl = q_entity->declaration().as_entity();
    if (!ent_decl) return false;
    const auto attrs = ent_decl->all_attributes();
    for (size_t i = 0; i < attrs.size(); ++i) {
        try {
            AttributeValue v = q_entity->get_attribute_value(i);
            if (v.isNull()) continue;
            if (v.type() == IfcUtil::Argument_ENTITY_INSTANCE) {
                auto* ref = (IfcUtil::IfcBaseClass*)v;
                if (ref && is_measure_entity(ref)) {
                    std::string resolved;
                    if (resolve_measure_value(ref, resolved)) {
                        out = resolved;
                        return true;
                    }
                }
            } else if (v.type() == IfcUtil::Argument_DOUBLE || v.type() == IfcUtil::Argument_INT) {
                out = argument_to_display_string(v);
                return true;
            }
        } catch (...) {}
    }
    return false;
}
} // namespace
#endif

char* ifc_entity_attributes(IfcModelHandle handle, IfcEntityId id, int* out_len) {
    const char* empty = "[]";
#ifdef IFC_OPENSHELL_AVAILABLE
    if (!handle) {
        *out_len = strlen(empty);
        char* result = new char[*out_len + 1];
        memcpy(result, empty, *out_len + 1);
        return result;
    }

    IfcModel* model = static_cast<IfcModel*>(handle);
    if (!model->initialized || !model->file) {
        *out_len = strlen(empty);
        char* result = new char[*out_len + 1];
        memcpy(result, empty, *out_len + 1);
        return result;
    }

    try {
        auto entity = model->file->instance_by_id(static_cast<int>(id));
        if (!entity) {
            *out_len = strlen(empty);
            char* result = new char[*out_len + 1];
            memcpy(result, empty, *out_len + 1);
            return result;
        }

        auto* base_entity = entity->as<IfcUtil::IfcBaseEntity>();
        if (!base_entity) {
            *out_len = strlen(empty);
            char* result = new char[*out_len + 1];
            memcpy(result, empty, *out_len + 1);
            return result;
        }

        const auto& decl = base_entity->declaration();
        const auto* entity_decl = decl.as_entity();
        if (!entity_decl) {
            *out_len = strlen(empty);
            char* result = new char[*out_len + 1];
            memcpy(result, empty, *out_len + 1);
            return result;
        }

        const auto all_attrs = entity_decl->all_attributes();

        std::ostringstream json;
        json << "[";
        for (size_t i = 0; i < all_attrs.size(); i++) {
            if (i > 0) json << ",";
            const auto* attr = all_attrs[i];
            const std::string& attr_name = attr->name();

            json << "{\"name\":\"";
            for (char c : attr_name) {
                if (c == '"') json << "\\\"";
                else if (c == '\\') json << "\\\\";
                else json << c;
            }
            json << "\",\"value\":\"";

            try {
                auto value = base_entity->get(attr_name);
                if (!value.isNull()) {
                    std::string str_value = argument_to_display_string(value);
                    for (char c : str_value) {
                        if (c == '"') json << "\\\"";
                        else if (c == '\\') json << "\\\\";
                        else if (c == '\n') json << "\\n";
                        else if (c == '\r') json << "\\r";
                        else if (c == '\t') json << "\\t";
                        else json << c;
                    }
                }
            } catch (...) {
                // leave value empty
            }
            json << "\"}";
        }
        json << "]";

        std::string json_str = json.str();
        *out_len = json_str.length();
        char* result = new char[*out_len + 1];
        memcpy(result, json_str.c_str(), *out_len + 1);
        return result;
    } catch (const std::exception& e) {
        std::cerr << "[IFC] Exception in ifc_entity_attributes: " << e.what() << std::endl;
        *out_len = strlen(empty);
        char* result = new char[*out_len + 1];
        memcpy(result, empty, *out_len + 1);
        return result;
    }
#else
    (void)handle;
    (void)id;
    *out_len = strlen(empty);
    char* result = new char[*out_len + 1];
    memcpy(result, empty, *out_len + 1);
    return result;
#endif
}

const char* ifc_entity_global_id(IfcModelHandle handle, IfcEntityId id) {
    static thread_local std::string gid;
#ifdef IFC_OPENSHELL_AVAILABLE
    if (!handle) {
        gid = "";
        return gid.c_str();
    }

    IfcModel* model = static_cast<IfcModel*>(handle);
    try {
        auto entity = model->file->instance_by_id(id);
        if (entity) {
            auto* base_entity = entity->as<IfcUtil::IfcBaseEntity>();
            if (base_entity) {
                gid = base_entity->get_value<std::string>("GlobalId", "");
                return gid.c_str();
            }
        }
    } catch (...) {}
#else
    (void)handle;
    (void)id;
#endif

    gid = "";
    return gid.c_str();
}

namespace {
// Escape a string for embedding inside a JSON string literal.
void append_json_escaped(std::ostringstream& json, const std::string& s) {
    json << "\"";
    for (char c : s) {
        if (c == '"') json << "\\\"";
        else if (c == '\\') json << "\\\\";
        else if (c == '\n') json << "\\n";
        else if (c == '\r') json << "\\r";
        else if (c == '\t') json << "\\t";
        else json << c;
    }
    json << "\"";
}
} // namespace

char* ifc_entity_property_sets(IfcModelHandle handle, IfcEntityId id, int* out_len) {
    const char* empty = "[]";
    auto write_json = [&](const std::string& json_str) {
        *out_len = json_str.length();
        char* result = new char[*out_len + 1];
        memcpy(result, json_str.c_str(), *out_len + 1);
        return result;
    };

#ifdef IFC_OPENSHELL_AVAILABLE
    if (!handle) return write_json(empty);

    IfcModel* model = static_cast<IfcModel*>(handle);
    if (!model->initialized || !model->file) return write_json(empty);

    try {
        auto target = model->file->instance_by_id(static_cast<int>(id));
        if (!target) return write_json(empty);

        auto rels = model->file->instances_by_type("IfcRelDefinesByProperties");
        if (!rels || rels->size() == 0) return write_json(empty);

        std::ostringstream json;
        json << "[";
        bool first = true;

        for (auto rel_it = rels->begin(); rel_it != rels->end(); ++rel_it) {
            auto* rel_base = *rel_it;
            if (!rel_base) continue;
            auto* rel = rel_base->as<IfcUtil::IfcBaseEntity>();
            if (!rel) continue;

            // The element can be related via RelatedObjects (IFC4+)
            // or RelatingBuildingElement (IFC2x3).
            bool matches = false;
            try {
                auto objs = rel->get_value<boost::shared_ptr<aggregate_of_instance>>("RelatedObjects");
                for (auto obj_it = objs->begin(); obj_it != objs->end(); ++obj_it) {
                    if ((*obj_it) && (*obj_it)->id() == target->id()) {
                        matches = true;
                        break;
                    }
                }
            } catch (...) {}
            if (!matches) {
                try {
                    auto* building_element = rel->get_value<IfcUtil::IfcBaseClass*>("RelatingBuildingElement");
                    if (building_element && building_element->id() == target->id()) {
                        matches = true;
                    }
                } catch (...) {}
            }
            if (!matches) continue;

            auto* def_base = rel->get_value<IfcUtil::IfcBaseClass*>("RelatingPropertyDefinition");
            if (!def_base) continue;
            auto* def_entity = def_base->as<IfcUtil::IfcBaseEntity>();
            if (!def_entity) continue;

            const std::string def_type = def_entity->declaration().name();
            if (def_type != "IfcPropertySet" && def_type != "IfcElementQuantity") continue;

            std::string def_name;
            try {
                def_name = def_entity->get_value<std::string>("Name", "");
            } catch (...) {}

            std::vector<std::pair<std::string, std::string>> props;

            if (def_type == "IfcPropertySet") {
                auto props_agg = def_entity->get_value<boost::shared_ptr<aggregate_of_instance>>("HasProperties");
                if (props_agg) {
                    for (auto prop_it = props_agg->begin(); prop_it != props_agg->end(); ++prop_it) {
                        auto* prop_base = *prop_it;
                        if (!prop_base) continue;
                        auto* prop = prop_base->as<IfcUtil::IfcBaseEntity>();
                        if (!prop) continue;

                        std::string p_name;
                        std::string p_value;
                        try {
                            p_name = prop->get_value<std::string>("Name", "");
                        } catch (...) {}

                        const std::string p_type = prop->declaration().name();
                        if (p_type.find("IfcPropertySingle") != std::string::npos) {
                            // NominalValue is an IfcValue select (boolean, label, real, ...),
                            // typically an entity reference to a measure type.
                            try {
                                p_value = property_value_to_display(prop->get("NominalValue"));
                            } catch (...) {}
                        } else if (p_type == "IfcPropertyEnumeratedValue") {
                            // Join the enumerated value names, e.g. "A/B/C".
                            try {
                                auto enum_values = prop->get_value<boost::shared_ptr<aggregate_of_instance>>("EnumeratedValues");
                                bool first_enum = true;
                                for (auto enum_it = enum_values->begin(); enum_it != enum_values->end(); ++enum_it) {
                                    auto* enum_base = *enum_it;
                                    if (!enum_base) continue;
                                    auto* enum_value = enum_base->as<IfcUtil::IfcBaseEntity>();
                                    if (!enum_value) continue;
                                    if (!first_enum) p_value += "/";
                                    first_enum = false;
                                    try {
                                        p_value += enum_value->get_value<std::string>("Name", "");
                                    } catch (...) {}
                                }
                            } catch (...) {}
                        } else if (p_type == "IfcPropertyTable") {
                            try {
                                p_value = property_value_to_display(prop->get("Rows"));
                                if (p_value.empty()) p_value = "(table)";
                            } catch (...) {
                                p_value = "(table)";
                            }
                        }
                        props.emplace_back(p_name, p_value);
                    }
                }
            } else { // IfcElementQuantity
                auto quantities = def_entity->get_value<boost::shared_ptr<aggregate_of_instance>>("Quantities");
                if (quantities) {
                    for (auto q_it = quantities->begin(); q_it != quantities->end(); ++q_it) {
                        auto* q_base = *q_it;
                        if (!q_base) continue;
                        auto* q_entity = q_base->as<IfcUtil::IfcBaseEntity>();
                        if (!q_entity) continue;

                        std::string q_name;
                        std::string q_value;
                        try {
                            q_name = q_entity->get_value<std::string>("Name", "");
                        } catch (...) {}

                        // The quantity entity stores its measure under a
                        // type-specific attribute (Length, Area, NominalValue...);
                        // resolve it to its scalar value.
                        quantity_to_display(q_entity, q_value);
                        props.emplace_back(q_name, q_value);
                    }
                }
            }

            if (!first) json << ",";
            first = false;

            json << "{";
            json << "\"name\": ";
            append_json_escaped(json, def_name);
            json << ", \"definition_type\": ";
            append_json_escaped(json, def_type);
            json << ", \"properties\": [";
            for (size_t i = 0; i < props.size(); i++) {
                if (i > 0) json << ",";
                json << "{\"name\": ";
                append_json_escaped(json, props[i].first);
                json << ", \"value\": ";
                append_json_escaped(json, props[i].second);
                json << "}";
            }
            json << "]}";
        }

        json << "]";
        return write_json(json.str());
    } catch (const std::exception& e) {
        std::cerr << "[IFC] Exception in ifc_entity_property_sets: " << e.what() << std::endl;
        return write_json(empty);
    }
#else
    (void)handle;
    (void)id;
    return write_json(empty);
#endif
}

#ifdef IFC_OPENSHELL_AVAILABLE
namespace {

struct UnitInfoCpp {
    std::string unit_type;
    std::string symbol;
    double si_factor = 1.0;
    std::string name;
    std::string prefix;
    bool valid = false;
};

struct RefCpp {
    unsigned id = 0;
    std::string ifc_type;
    std::string name;
};

struct RelationGroupCpp {
    std::string kind;
    std::string label;
    std::vector<RefCpp> entities;
};

std::string upper_norm(std::string s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '.' || c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        out.push_back((char)std::toupper((unsigned char)c));
    }
    return out;
}

std::string trim_copy(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string optional_string_value(bool present, const std::string& value) {
    if (!present) return "";
    return trim_copy(value);
}

void append_nullable_string(std::ostringstream& json, bool present, const std::string& value) {
    if (!present) {
        json << "null";
    } else {
        append_json_escaped(json, value);
    }
}

bool get_optional_string_attr(IfcUtil::IfcBaseEntity* e, const std::string& name, std::string& out) {
    if (!e) return false;
    try {
        AttributeValue v = e->get(name);
        if (v.isNull()) return false;
        out = argument_to_display_string(v);
        return !out.empty();
    } catch (...) {
        return false;
    }
}

std::string get_string_attr(IfcUtil::IfcBaseEntity* e, const std::string& name) {
    std::string value;
    if (get_optional_string_attr(e, name, value)) return value;
    return "";
}

bool get_optional_enum_attr(IfcUtil::IfcBaseEntity* e, const std::string& name, std::string& out) {
    std::string raw;
    if (!get_optional_string_attr(e, name, raw)) return false;
    std::string norm = upper_norm(raw);
    if (norm.empty()) return false;
    out = norm;
    return true;
}

std::string get_enum_attr(IfcUtil::IfcBaseEntity* e, const std::string& name) {
    std::string value;
    if (get_optional_enum_attr(e, name, value)) return value;
    return "";
}

IfcUtil::IfcBaseClass* get_entity_attr(IfcUtil::IfcBaseEntity* e, const std::string& name) {
    if (!e) return nullptr;
    try {
        AttributeValue v = e->get(name);
        if (v.isNull() || v.type() != IfcUtil::Argument_ENTITY_INSTANCE) return nullptr;
        return (IfcUtil::IfcBaseClass*)v;
    } catch (...) {
        return nullptr;
    }
}

std::vector<IfcUtil::IfcBaseEntity*> get_entity_list_attr(IfcUtil::IfcBaseEntity* e, const std::string& name) {
    std::vector<IfcUtil::IfcBaseEntity*> result;
    if (!e) return result;
    try {
        AttributeValue v = e->get(name);
        if (v.isNull()) return result;
        if (v.type() == IfcUtil::Argument_AGGREGATE_OF_ENTITY_INSTANCE) {
            auto agg = (boost::shared_ptr<aggregate_of_instance>)v;
            if (agg) {
                for (auto it = agg->begin(); it != agg->end(); ++it) {
                    if (*it) {
                        auto* entity = (*it)->as<IfcUtil::IfcBaseEntity>();
                        if (entity) result.push_back(entity);
                    }
                }
            }
        } else if (v.type() == IfcUtil::Argument_ENTITY_INSTANCE) {
            auto* ref = (IfcUtil::IfcBaseClass*)v;
            if (ref) {
                auto* entity = ref->as<IfcUtil::IfcBaseEntity>();
                if (entity) result.push_back(entity);
            }
        }
    } catch (...) {}
    return result;
}

bool entity_list_contains(IfcUtil::IfcBaseEntity* e, const std::string& attr_name, unsigned target_id) {
    for (auto* item : get_entity_list_attr(e, attr_name)) {
        if (item && item->id() == target_id) return true;
    }
    return false;
}

std::vector<double> get_double_list_attr(IfcUtil::IfcBaseEntity* e, const std::string& name) {
    std::vector<double> result;
    if (!e) return result;
    try {
        AttributeValue v = e->get(name);
        if (v.isNull()) return result;
        if (v.type() == IfcUtil::Argument_AGGREGATE_OF_DOUBLE) {
            result = (std::vector<double>)v;
        } else if (v.type() == IfcUtil::Argument_AGGREGATE_OF_INT) {
            auto ints = (std::vector<int>)v;
            result.assign(ints.begin(), ints.end());
        }
    } catch (...) {}
    return result;
}

bool attribute_to_double(const AttributeValue& v, double& out) {
    if (v.isNull()) return false;
    if (v.type() == IfcUtil::Argument_ENTITY_INSTANCE) {
        auto* ref = (IfcUtil::IfcBaseClass*)v;
        if (!ref) return false;
        try {
            return attribute_to_double(ref->get_attribute_value(0), out);
        } catch (...) {
            return false;
        }
    }
    try {
        if (v.type() == IfcUtil::Argument_DOUBLE || v.type() == IfcUtil::Argument_INT) {
            out = (double)v;
            return true;
        }
    } catch (...) {}
    return false;
}

bool get_double_attr(IfcUtil::IfcBaseEntity* e, const std::string& name, double& out) {
    if (!e) return false;
    try {
        return attribute_to_double(e->get(name), out);
    } catch (...) {
        return false;
    }
}

bool get_optional_bool_attr(IfcUtil::IfcBaseEntity* e, const std::string& name, bool& out) {
    if (!e) return false;
    try {
        AttributeValue v = e->get(name);
        if (v.isNull()) return false;
        std::string s = upper_norm(property_value_to_display(v));
        if (s == "TRUE" || s == "T" || s == "1") {
            out = true;
            return true;
        }
        if (s == "FALSE" || s == "F" || s == "0") {
            out = false;
            return true;
        }
    } catch (...) {}
    return false;
}

std::string parameter_type_name(const IfcParse::parameter_type* pt) {
    if (!pt) return "";
    if (auto nt = pt->as_named_type()) {
        if (nt->declared_type()) return nt->declared_type()->name();
    }
    if (auto st = pt->as_simple_type()) {
        switch (st->declared_type()) {
            case IfcParse::simple_type::binary_type: return "BINARY";
            case IfcParse::simple_type::boolean_type: return "BOOLEAN";
            case IfcParse::simple_type::integer_type: return "INTEGER";
            case IfcParse::simple_type::logical_type: return "LOGICAL";
            case IfcParse::simple_type::number_type: return "NUMBER";
            case IfcParse::simple_type::real_type: return "REAL";
            case IfcParse::simple_type::string_type: return "STRING";
            default: return "";
        }
    }
    if (auto at = pt->as_aggregation_type()) {
        return "AGGREGATE<" + parameter_type_name(at->type_of_element()) + ">";
    }
    return "";
}

std::string value_type_name(const AttributeValue& v) {
    if (v.isNull()) return "";
    if (v.type() == IfcUtil::Argument_ENTITY_INSTANCE) {
        auto* ref = (IfcUtil::IfcBaseClass*)v;
        if (ref) return ref->declaration().name();
        return "";
    }
    return IfcUtil::ArgumentTypeToString(v.type());
}

std::string prefix_symbol(const std::string& prefix) {
    if (prefix == "EXA") return "E";
    if (prefix == "PETA") return "P";
    if (prefix == "TERA") return "T";
    if (prefix == "GIGA") return "G";
    if (prefix == "MEGA") return "M";
    if (prefix == "KILO") return "k";
    if (prefix == "HECTO") return "h";
    if (prefix == "DECA") return "da";
    if (prefix == "DECI") return "d";
    if (prefix == "CENTI") return "c";
    if (prefix == "MILLI") return "m";
    if (prefix == "MICRO") return "µ";
    if (prefix == "NANO") return "n";
    if (prefix == "PICO") return "p";
    if (prefix == "FEMTO") return "f";
    if (prefix == "ATTO") return "a";
    return "";
}

double prefix_factor(const std::string& prefix) {
    if (prefix == "EXA") return 1e18;
    if (prefix == "PETA") return 1e15;
    if (prefix == "TERA") return 1e12;
    if (prefix == "GIGA") return 1e9;
    if (prefix == "MEGA") return 1e6;
    if (prefix == "KILO") return 1e3;
    if (prefix == "HECTO") return 1e2;
    if (prefix == "DECA") return 1e1;
    if (prefix == "DECI") return 1e-1;
    if (prefix == "CENTI") return 1e-2;
    if (prefix == "MILLI") return 1e-3;
    if (prefix == "MICRO") return 1e-6;
    if (prefix == "NANO") return 1e-9;
    if (prefix == "PICO") return 1e-12;
    if (prefix == "FEMTO") return 1e-15;
    if (prefix == "ATTO") return 1e-18;
    return 1.0;
}

std::string si_name_symbol(const std::string& name) {
    if (name == "METRE") return "m";
    if (name == "SQUARE_METRE") return "m²";
    if (name == "CUBIC_METRE") return "m³";
    if (name == "RADIAN") return "rad";
    if (name == "STERADIAN") return "sr";
    if (name == "DEGREE_CELSIUS") return "°C";
    if (name == "KELVIN") return "K";
    if (name == "GRAM") return "g";
    if (name == "SECOND") return "s";
    if (name == "AMPERE") return "A";
    if (name == "NEWTON") return "N";
    if (name == "PASCAL") return "Pa";
    if (name == "JOULE") return "J";
    if (name == "WATT") return "W";
    if (name == "HERTZ") return "Hz";
    if (name == "VOLT") return "V";
    if (name == "LUX") return "lx";
    if (name == "LUMEN") return "lm";
    if (name == "COULOMB") return "C";
    if (name == "FARAD") return "F";
    if (name == "OHM") return "Ω";
    if (name == "SIEMENS") return "S";
    if (name == "TESLA") return "T";
    if (name == "WEBER") return "Wb";
    if (name == "HENRY") return "H";
    if (name == "MOLE") return "mol";
    if (name == "CANDELA") return "cd";
    if (name == "BECQUEREL") return "Bq";
    if (name == "GRAY") return "Gy";
    if (name == "SIEVERT") return "Sv";
    return upper_norm(name);
}

std::string conversion_name_symbol(const std::string& raw_name) {
    std::string n = upper_norm(raw_name);
    if (n.find("DEGREE") != std::string::npos) return "°";
    if (n.find("FOOT") != std::string::npos) return "ft";
    if (n.find("INCH") != std::string::npos) return "in";
    if (n.find("YARD") != std::string::npos) return "yd";
    if (n.find("MILE") != std::string::npos) return "mi";
    if (n.find("POUND") != std::string::npos) return "lb";
    if (n.find("TONNE") != std::string::npos) return "t";
    if (n.find("MINUTE") != std::string::npos) return "min";
    if (n.find("HOUR") != std::string::npos) return "h";
    if (n.find("DAY") != std::string::npos) return "d";
    if (n.find("LITRE") != std::string::npos) return "L";
    if (n.find("GALLON") != std::string::npos) return "gal";
    return trim_copy(raw_name);
}

bool unit_info_from_entity(IfcUtil::IfcBaseEntity* unit, UnitInfoCpp& out, int depth = 0);

bool measure_with_unit_factor(IfcUtil::IfcBaseEntity* mwu, double& factor) {
    if (!mwu) return false;
    try {
        double value = 0.0;
        if (!attribute_to_double(mwu->get("ValueComponent"), value)) return false;
        double unit_factor = 1.0;
        auto* unit_comp = get_entity_attr(mwu, "UnitComponent");
        if (unit_comp) {
            auto* unit_entity = unit_comp->as<IfcUtil::IfcBaseEntity>();
            UnitInfoCpp comp;
            if (unit_entity && unit_info_from_entity(unit_entity, comp, 1)) {
                unit_factor = comp.si_factor;
            }
        }
        factor = value * unit_factor;
        return true;
    } catch (...) {
        return false;
    }
}

bool unit_info_from_entity(IfcUtil::IfcBaseEntity* unit, UnitInfoCpp& out, int depth) {
    if (!unit || depth > 4) return false;
    const std::string kind = unit->declaration().name();
    std::string unit_type = get_enum_attr(unit, "UnitType");

    if (kind == "IfcSIUnit") {
        std::string prefix = get_enum_attr(unit, "Prefix");
        std::string name = get_enum_attr(unit, "Name");
        int dim = 1;
        if (name == "SQUARE_METRE") dim = 2;
        else if (name == "CUBIC_METRE") dim = 3;
        double pf = prefix_factor(prefix);
        double factor = std::pow(pf, dim);
        if (unit_type == "MASSUNIT" && name == "GRAM") factor *= 0.001;
        std::string sym = prefix_symbol(prefix) + si_name_symbol(name);
        out.unit_type = unit_type;
        out.symbol = sym;
        out.si_factor = factor;
        out.name = name;
        out.prefix = prefix;
        out.valid = true;
        return true;
    }

    if (kind == "IfcConversionBasedUnit" || kind == "IfcConversionBasedUnitWithOffset") {
        std::string name = get_string_attr(unit, "Name");
        auto* conversion = get_entity_attr(unit, "ConversionFactor");
        double factor = 1.0;
        if (!conversion) return false;
        auto* conversion_entity = conversion->as<IfcUtil::IfcBaseEntity>();
        if (!measure_with_unit_factor(conversion_entity, factor)) return false;
        out.unit_type = unit_type;
        out.symbol = conversion_name_symbol(name);
        out.si_factor = factor;
        out.name = name;
        out.prefix = "";
        out.valid = true;
        return true;
    }

    if (kind == "IfcContextDependentUnit") {
        std::string name = get_string_attr(unit, "Name");
        if (!name.empty()) {
            out.unit_type = unit_type;
            out.symbol = name;
            out.si_factor = 1.0;
            out.name = name;
            out.valid = true;
            return true;
        }
    }
    return false;
}

bool unit_info_from_attribute(const AttributeValue& v, UnitInfoCpp& out) {
    if (v.isNull() || v.type() != IfcUtil::Argument_ENTITY_INSTANCE) return false;
    auto* ref = (IfcUtil::IfcBaseClass*)v;
    if (!ref) return false;
    auto* entity = ref->as<IfcUtil::IfcBaseEntity>();
    return entity && unit_info_from_entity(entity, out);
}

void append_unit_json(std::ostringstream& json, const UnitInfoCpp& u) {
    json << "{\"unit_type\":";
    append_json_escaped(json, u.unit_type);
    json << ",\"symbol\":";
    append_json_escaped(json, u.symbol);
    json << ",\"si_factor\":" << u.si_factor;
    json << ",\"name\":";
    if (u.name.empty()) json << "null";
    else append_json_escaped(json, u.name);
    json << ",\"prefix\":";
    if (u.prefix.empty()) json << "null";
    else append_json_escaped(json, u.prefix);
    json << "}";
}

std::vector<UnitInfoCpp> collect_project_units(IfcModel* model) {
    std::vector<UnitInfoCpp> result;
    if (!model || !model->file) return result;
    try {
        auto projects = model->file->instances_by_type("IfcProject");
        if (!projects) return result;
        for (auto it = projects->begin(); it != projects->end(); ++it) {
            if (!*it) continue;
            auto* project = (*it)->as<IfcUtil::IfcBaseEntity>();
            if (!project) continue;
            auto* assignment = get_entity_attr(project, "UnitsInContext");
            if (!assignment) continue;
            auto* assignment_entity = assignment->as<IfcUtil::IfcBaseEntity>();
            if (!assignment_entity) continue;
            for (auto* unit : get_entity_list_attr(assignment_entity, "Units")) {
                UnitInfoCpp info;
                if (unit_info_from_entity(unit, info)) {
                    bool exists = false;
                    for (const auto& existing : result) {
                        if (existing.unit_type == info.unit_type) {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists) result.push_back(info);
                }
            }
        }
    } catch (...) {}
    return result;
}

void append_entity_ref_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* entity) {
    if (!entity) {
        json << "null";
        return;
    }
    json << "{\"id\":" << entity->id()
         << ",\"ifc_type\":";
    append_json_escaped(json, entity->declaration().name());
    json << ",\"name\":";
    append_json_escaped(json, get_string_attr(entity, "Name"));
    json << "}";
}

void append_entity_attributes_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* entity) {
    json << "[";
    if (entity) {
        const auto& decl = entity->declaration();
        const auto* entity_decl = decl.as_entity();
        if (entity_decl) {
            const auto attrs = entity_decl->all_attributes();
            for (size_t i = 0; i < attrs.size(); ++i) {
                if (i > 0) json << ",";
                const auto* attr = attrs[i];
                std::string attr_name = attr ? attr->name() : ("attr_" + std::to_string(i));
                std::string attr_type = attr ? parameter_type_name(attr->type_of_attribute()) : "";
                std::string attr_value;
                try {
                    AttributeValue v = entity->get_attribute_value(i);
                    if (!v.isNull()) attr_value = property_value_to_display(v);
                } catch (...) {}
                json << "{\"name\":";
                append_json_escaped(json, attr_name);
                json << ",\"value\":";
                append_json_escaped(json, attr_value);
                json << ",\"value_type\":";
                append_json_escaped(json, attr_type);
                json << ",\"unit\":null}";
            }
        }
    }
    json << "]";
}

void append_entity_info_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* entity) {
    json << "{\"id\":" << (entity ? entity->id() : 0) << ",\"ifc_type\":";
    append_json_escaped(json, entity ? entity->declaration().name() : "");
    json << ",\"global_id\":";
    append_json_escaped(json, entity ? get_string_attr(entity, "GlobalId") : "");

    std::string value;
    bool has;
    json << ",\"name\":";
    has = entity && get_optional_string_attr(entity, "Name", value);
    append_nullable_string(json, has, value);

    json << ",\"description\":";
    value.clear();
    has = entity && get_optional_string_attr(entity, "Description", value);
    append_nullable_string(json, has, value);

    json << ",\"object_type\":";
    value.clear();
    has = entity && get_optional_string_attr(entity, "ObjectType", value);
    append_nullable_string(json, has, value);

    json << ",\"tag\":";
    value.clear();
    has = entity && get_optional_string_attr(entity, "Tag", value);
    append_nullable_string(json, has, value);

    json << ",\"predefined_type\":";
    value.clear();
    has = entity && get_optional_enum_attr(entity, "PredefinedType", value);
    append_nullable_string(json, has, value);

    json << ",\"attributes\":";
    append_entity_attributes_json(json, entity);
    json << "}";
}

void append_property_child_json(std::ostringstream& json, const std::string& name, const AttributeValue& value, const UnitInfoCpp* unit, const std::string& value_type, int depth);
void append_property_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* prop, int depth);

void append_plain_property_json(std::ostringstream& json, const std::string& name, const std::string& value, const std::string& value_type, const UnitInfoCpp* unit, const std::vector<std::string>& children_json) {
    json << "{\"name\":";
    append_json_escaped(json, name);
    json << ",\"value\":";
    append_json_escaped(json, value);
    json << ",\"value_type\":";
    append_json_escaped(json, value_type);
    json << ",\"unit\":";
    if (unit && unit->valid) append_unit_json(json, *unit);
    else json << "null";
    json << ",\"children\":[";
    for (size_t i = 0; i < children_json.size(); ++i) {
        if (i > 0) json << ",";
        json << children_json[i];
    }
    json << "]}";
}

std::string render_property_json(IfcUtil::IfcBaseEntity* prop, int depth) {
    std::ostringstream json;
    append_property_json(json, prop, depth);
    return json.str();
}

std::string render_property_child_json(const std::string& name, const AttributeValue& value, const UnitInfoCpp* unit, const std::string& value_type) {
    std::ostringstream json;
    append_property_child_json(json, name, value, unit, value_type, 0);
    return json.str();
}

void append_property_child_json(std::ostringstream& json, const std::string& name, const AttributeValue& value, const UnitInfoCpp* unit, const std::string& value_type, int depth) {
    (void)depth;
    std::string text;
    if (!value.isNull()) text = property_value_to_display(value);
    std::string vtype = value_type;
    if (vtype.empty()) vtype = value_type_name(value);
    append_plain_property_json(json, name, text, vtype, unit, {});
}

void append_property_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* prop, int depth) {
    if (!prop || depth > 6) {
        json << "{\"name\":\"\",\"value\":\"\",\"value_type\":\"\",\"unit\":null,\"children\":[]}";
        return;
    }
    const std::string kind = prop->declaration().name();
    const std::string name = get_string_attr(prop, "Name");
    std::string value;
    std::string value_type = kind;
    UnitInfoCpp unit_info;
    bool has_unit = false;
    std::vector<std::string> children;

    try {
        AttributeValue unit_attr = prop->get("Unit");
        if (unit_info_from_attribute(unit_attr, unit_info)) has_unit = true;
    } catch (...) {}

    if (kind == "IfcPropertySingleValue" || kind.find("IfcPropertySingle") != std::string::npos) {
        AttributeValue nominal = prop->get("NominalValue");
        value = property_value_to_display(nominal);
        std::string vtype = value_type_name(nominal);
        if (!vtype.empty()) value_type = vtype;
    } else if (kind == "IfcPropertyEnumeratedValue") {
        std::vector<std::string> values;
        auto list = get_entity_list_attr(prop, "EnumerationValues");
        if (list.empty()) list = get_entity_list_attr(prop, "EnumeratedValues");
        for (auto* e : list) values.push_back(get_string_attr(e, "Name"));
        if (values.empty()) {
            // Some schemas store the enumeration names as strings.
            try {
                AttributeValue v = prop->get("EnumerationValues");
                if (!v.isNull() && v.type() == IfcUtil::Argument_AGGREGATE_OF_STRING) {
                    values = (std::vector<std::string>)v;
                }
            } catch (...) {}
        }
        for (size_t i = 0; i < values.size(); ++i) {
            if (i > 0) value += "/";
            value += values[i];
        }
    } else if (kind == "IfcPropertyListValue") {
        std::vector<std::string> values;
        auto list = get_entity_list_attr(prop, "ListValues");
        for (auto* e : list) values.push_back(get_string_attr(e, "Name"));
        if (values.empty()) {
            try {
                AttributeValue v = prop->get("ListValues");
                if (!v.isNull()) {
                    if (v.type() == IfcUtil::Argument_AGGREGATE_OF_DOUBLE) {
                        auto nums = (std::vector<double>)v;
                        for (double d : nums) values.push_back(std::to_string(d));
                    } else if (v.type() == IfcUtil::Argument_AGGREGATE_OF_INT) {
                        auto nums = (std::vector<int>)v;
                        for (int d : nums) values.push_back(std::to_string(d));
                    } else if (v.type() == IfcUtil::Argument_AGGREGATE_OF_STRING) {
                        values = (std::vector<std::string>)v;
                    }
                }
            } catch (...) {}
        }
        for (size_t i = 0; i < values.size(); ++i) {
            if (i > 0) value += ", ";
            value += values[i];
        }
    } else if (kind == "IfcPropertyBoundedValue") {
        const char* comp_names[3] = {"LowerBoundValue", "UpperBoundValue", "SetPointValue"};
        const char* labels[3] = {"Lower bound", "Upper bound", "Set point"};
        for (int i = 0; i < 3; ++i) {
            try {
                AttributeValue v = prop->get(comp_names[i]);
                if (!v.isNull()) {
                    std::string child_text = property_value_to_display(v);
                    if (!value.empty()) value += " .. ";
                    value += child_text;
                    children.push_back(render_property_child_json(labels[i], v, has_unit ? &unit_info : nullptr, value_type_name(v)));
                }
            } catch (...) {}
        }
    } else if (kind == "IfcPropertyTableValue") {
        value = "(table)";
    } else if (kind == "IfcComplexProperty") {
        value = get_string_attr(prop, "UsageName");
        for (auto* child : get_entity_list_attr(prop, "HasProperties")) {
            children.push_back(render_property_json(child, depth + 1));
        }
    } else if (kind == "IfcPropertyReferenceValue") {
        try {
            value = property_value_to_display(prop->get("PropertyReference"));
        } catch (...) {}
    } else {
        try {
            AttributeValue v = prop->get("NominalValue");
            if (!v.isNull()) {
                value = property_value_to_display(v);
                std::string vtype = value_type_name(v);
                if (!vtype.empty()) value_type = vtype;
            }
        } catch (...) {}
    }

    append_plain_property_json(json, name, value, value_type, has_unit ? &unit_info : nullptr, children);
}

void append_quantity_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* quantity, int depth = 0) {
    if (!quantity || depth > 6) {
        json << "{\"name\":\"\",\"value\":\"\",\"value_type\":\"\",\"unit\":null,\"children\":[]}";
        return;
    }
    const std::string kind = quantity->declaration().name();
    const std::string name = get_string_attr(quantity, "Name");
    UnitInfoCpp unit_info;
    bool has_unit = false;
    try {
        AttributeValue unit_attr = quantity->get("Unit");
        if (unit_info_from_attribute(unit_attr, unit_info)) has_unit = true;
    } catch (...) {}

    if (kind == "IfcPhysicalComplexQuantity") {
        std::vector<std::string> children;
        for (auto* child : get_entity_list_attr(quantity, "HasQuantities")) {
            std::ostringstream child_json;
            append_quantity_json(child_json, child, depth + 1);
            children.push_back(child_json.str());
        }
        std::string discrimination = get_string_attr(quantity, "Discrimination");
        append_plain_property_json(json, name, discrimination, kind, has_unit ? &unit_info : nullptr, children);
        return;
    }

    std::string value;
    quantity_to_display(quantity, value);
    append_plain_property_json(json, name, value, kind, has_unit ? &unit_info : nullptr, {});
}

bool append_property_set_definition_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* def) {
    if (!def) return false;
    const std::string def_type = def->declaration().name();
    if (def_type != "IfcPropertySet" && def_type != "IfcElementQuantity") return false;
    const std::string def_name = get_string_attr(def, "Name");
    json << "{\"name\":";
    append_json_escaped(json, def_name);
    json << ",\"definition_type\":";
    append_json_escaped(json, def_type);
    json << ",\"properties\":[";
    bool first = true;
    if (def_type == "IfcPropertySet") {
        for (auto* prop : get_entity_list_attr(def, "HasProperties")) {
            if (!first) json << ",";
            first = false;
            append_property_json(json, prop, 0);
        }
    } else {
        for (auto* q : get_entity_list_attr(def, "Quantities")) {
            if (!first) json << ",";
            first = false;
            append_quantity_json(json, q);
        }
    }
    json << "]}";
    return true;
}

void append_rel_property_sets_json(std::ostringstream& json, IfcModel* model, unsigned target_id) {
    json << "[";
    bool first = true;
    try {
        auto rels = model->file->instances_by_type("IfcRelDefinesByProperties");
        if (rels) {
            for (auto rel_it = rels->begin(); rel_it != rels->end(); ++rel_it) {
                if (!*rel_it) continue;
                auto* rel = (*rel_it)->as<IfcUtil::IfcBaseEntity>();
                if (!rel) continue;
                bool matches = entity_list_contains(rel, "RelatedObjects", target_id);
                if (!matches) {
                    auto* rel_obj = get_entity_attr(rel, "RelatingBuildingElement");
                    if (rel_obj && rel_obj->id() == target_id) matches = true;
                }
                if (!matches) continue;
                auto* def = get_entity_attr(rel, "RelatingPropertyDefinition");
                if (!def) continue;
                auto* def_entity = def->as<IfcUtil::IfcBaseEntity>();
                std::ostringstream entry;
                if (def_entity && append_property_set_definition_json(entry, def_entity)) {
                    if (!first) json << ",";
                    first = false;
                    json << entry.str();
                }
            }
        }
    } catch (...) {}
    json << "]";
}

void append_type_property_sets_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* type_entity) {
    json << "[";
    bool first = true;
    if (type_entity) {
        for (auto* def : get_entity_list_attr(type_entity, "HasPropertySets")) {
            std::ostringstream entry;
            if (append_property_set_definition_json(entry, def)) {
                if (!first) json << ",";
                first = false;
                json << entry.str();
            }
        }
    }
    json << "]";
}

std::string get_material_name(IfcUtil::IfcBaseEntity* material) {
    return material ? get_string_attr(material, "Name") : "";
}

void append_material_layer_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* layer) {
    std::string layer_name;
    auto* material_ref = get_entity_attr(layer, "Material");
    auto* material = material_ref ? material_ref->as<IfcUtil::IfcBaseEntity>() : nullptr;
    layer_name = get_material_name(material);
    if (layer_name.empty()) layer_name = get_string_attr(layer, "Name");
    double thickness = 0.0;
    bool has_thickness = get_double_attr(layer, "LayerThickness", thickness);
    std::string category;
    bool has_category = get_optional_string_attr(layer, "Category", category);
    bool ventilated = false;
    bool has_ventilated = get_optional_bool_attr(layer, "IsVentilated", ventilated);

    json << "{\"name\":";
    append_json_escaped(json, layer_name);
    json << ",\"thickness\":";
    if (has_thickness) {
        json << "{\"raw\":";
        append_json_escaped(json, std::to_string(thickness));
        json << ",\"unit\":null}";
    } else {
        json << "null";
    }
    json << ",\"category\":";
    append_nullable_string(json, has_category, category);
    json << ",\"is_ventilated\":";
    if (has_ventilated) json << (ventilated ? "true" : "false");
    else json << "null";
    json << "}";
}

void append_layer_set_layers_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* layer_set) {
    json << "[";
    bool first = true;
    for (auto* layer : get_entity_list_attr(layer_set, "MaterialLayers")) {
        if (!first) json << ",";
        first = false;
        append_material_layer_json(json, layer);
    }
    json << "]";
}

void append_material_info_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* rel_material) {
    if (!rel_material) return;
    const std::string kind = rel_material->declaration().name();
    if (kind == "IfcMaterial") {
        std::string name = get_string_attr(rel_material, "Name");
        std::string category;
        bool has_cat = get_optional_string_attr(rel_material, "Category", category);
        std::string description;
        bool has_desc = get_optional_string_attr(rel_material, "Description", description);
        json << "{\"name\":";
        append_json_escaped(json, name);
        json << ",\"kind\":";
        append_json_escaped(json, kind);
        json << ",\"category\":";
        append_nullable_string(json, has_cat, category);
        json << ",\"description\":";
        append_nullable_string(json, has_desc, description);
        json << ",\"layers\":[],\"profiles\":[],\"constituents\":[]}";
        return;
    }
    if (kind == "IfcMaterialList") {
        json << "{\"name\":\"\",\"kind\":";
        append_json_escaped(json, kind);
        json << ",\"category\":null,\"description\":null,\"layers\":[],\"profiles\":[],\"constituents\":[";
        bool first = true;
        for (auto* material : get_entity_list_attr(rel_material, "Materials")) {
            if (!first) json << ",";
            first = false;
            std::ostringstream item;
            append_json_escaped(item, get_material_name(material));
            json << item.str();
        }
        json << "]}";
        return;
    }

    IfcUtil::IfcBaseEntity* layer_set = nullptr;
    std::string set_name;
    bool has_set_name = false;
    if (kind == "IfcMaterialLayerSetUsage" || kind == "IfcMaterialLayerSet") {
        if (kind == "IfcMaterialLayerSetUsage") {
            auto* for_set = get_entity_attr(rel_material, "ForLayerSet");
            layer_set = for_set ? for_set->as<IfcUtil::IfcBaseEntity>() : nullptr;
        } else {
            layer_set = rel_material;
        }
        if (layer_set) {
            has_set_name = get_optional_string_attr(layer_set, "LayerSetName", set_name);
            if (!has_set_name) has_set_name = get_optional_string_attr(layer_set, "Name", set_name);
        }
        json << "{\"name\":";
        append_json_escaped(json, set_name);
        json << ",\"kind\":";
        append_json_escaped(json, kind);
        json << ",\"category\":null,\"description\":null,\"layers\":";
        if (kind == "IfcMaterialLayerSetUsage" || kind == "IfcMaterialLayerSet") {
            append_layer_set_layers_json(json, layer_set);
        } else {
            json << "[]";
        }
        json << ",\"profiles\":[],\"constituents\":[]}";
        return;
    }

    if (kind == "IfcMaterialProfileSetUsage" || kind == "IfcMaterialProfileSet") {
        IfcUtil::IfcBaseEntity* profile_set = rel_material;
        if (kind == "IfcMaterialProfileSetUsage") {
            auto* for_set = get_entity_attr(rel_material, "ForProfileSet");
            profile_set = for_set ? for_set->as<IfcUtil::IfcBaseEntity>() : nullptr;
        }
        std::string name = profile_set ? get_string_attr(profile_set, "Name") : "";
        json << "{\"name\":";
        append_json_escaped(json, name);
        json << ",\"kind\":";
        append_json_escaped(json, kind);
        json << ",\"category\":null,\"description\":null,\"layers\":[],\"profiles\":[";
        bool first = true;
        if (profile_set) {
            for (auto* profile : get_entity_list_attr(profile_set, "MaterialProfiles")) {
                if (!first) json << ",";
                first = false;
                auto* mat_ref = get_entity_attr(profile, "Material");
                auto* mat = mat_ref ? mat_ref->as<IfcUtil::IfcBaseEntity>() : nullptr;
                std::string text = get_material_name(mat);
                auto* prof_ref = get_entity_attr(profile, "Profile");
                if (prof_ref) {
                    auto* prof = prof_ref->as<IfcUtil::IfcBaseEntity>();
                    if (prof) {
                        std::string pname = get_string_attr(prof, "ProfileName");
                        if (!pname.empty()) {
                            if (!text.empty()) text += " ";
                            text += "[" + prof->declaration().name() + ": " + pname + "]";
                        }
                    }
                }
                append_json_escaped(json, text);
            }
        }
        json << "],\"constituents\":[]}";
        return;
    }

    if (kind == "IfcMaterialConstituentSet") {
        std::string name = get_string_attr(rel_material, "Name");
        json << "{\"name\":";
        append_json_escaped(json, name);
        json << ",\"kind\":";
        append_json_escaped(json, kind);
        json << ",\"category\":null,\"description\":null,\"layers\":[],\"profiles\":[],\"constituents\":[";
        bool first = true;
        for (auto* constituent : get_entity_list_attr(rel_material, "MaterialConstituents")) {
            if (!first) json << ",";
            first = false;
            std::string cname = get_string_attr(constituent, "Name");
            auto* mat_ref = get_entity_attr(constituent, "Material");
            auto* mat = mat_ref ? mat_ref->as<IfcUtil::IfcBaseEntity>() : nullptr;
            std::string text = cname;
            std::string mname = get_material_name(mat);
            if (!mname.empty()) {
                if (!text.empty()) text += ": ";
                text += mname;
            }
            append_json_escaped(json, text);
        }
        json << "]}";
        return;
    }

    // Fallback for other material definitions.
    json << "{\"name\":";
    append_json_escaped(json, get_string_attr(rel_material, "Name"));
    json << ",\"kind\":";
    append_json_escaped(json, kind);
    json << ",\"category\":null,\"description\":null,\"layers\":[],\"profiles\":[],\"constituents\":[]}";
}

void append_materials_json(std::ostringstream& json, IfcModel* model, unsigned target_id) {
    json << "[";
    bool first = true;
    try {
        auto rels = model->file->instances_by_type("IfcRelAssociatesMaterial");
        if (rels) {
            for (auto rel_it = rels->begin(); rel_it != rels->end(); ++rel_it) {
                if (!*rel_it) continue;
                auto* rel = (*rel_it)->as<IfcUtil::IfcBaseEntity>();
                if (!rel) continue;
                if (!entity_list_contains(rel, "RelatedObjects", target_id)) continue;
                auto* mat_ref = get_entity_attr(rel, "RelatingMaterial");
                if (!mat_ref) continue;
                auto* mat = mat_ref->as<IfcUtil::IfcBaseEntity>();
                if (!mat) continue;
                std::ostringstream item;
                append_material_info_json(item, mat);
                if (!first) json << ",";
                first = false;
                json << item.str();
                // IfcMaterialList: emit each material inside the list as its own entry.
                if (mat->declaration().name() == "IfcMaterialList") {
                    for (auto* material : get_entity_list_attr(mat, "Materials")) {
                        std::ostringstream single;
                        append_material_info_json(single, material);
                        if (!first) json << ",";
                        first = false;
                        json << single.str();
                    }
                }
            }
        }
    } catch (...) {}
    json << "]";
}

void append_classifications_json(std::ostringstream& json, IfcModel* model, unsigned target_id) {
    json << "[";
    bool first = true;
    try {
        auto rels = model->file->instances_by_type("IfcRelAssociatesClassification");
        if (rels) {
            for (auto rel_it = rels->begin(); rel_it != rels->end(); ++rel_it) {
                if (!*rel_it) continue;
                auto* rel = (*rel_it)->as<IfcUtil::IfcBaseEntity>();
                if (!rel) continue;
                if (!entity_list_contains(rel, "RelatedObjects", target_id)) continue;
                auto* ref_class = get_entity_attr(rel, "RelatingClassification");
                if (!ref_class) continue;
                auto* current = ref_class->as<IfcUtil::IfcBaseEntity>();
                if (!current) continue;

                std::string identification, name, source, edition, edition_date, location, description, classification_name;
                bool has_id = false, has_name = false, has_source = false, has_edition = false, has_date = false, has_loc = false, has_desc = false, has_class_name = false;
                unsigned ref_id = current->id();
                int guard = 0;
                while (current && guard++ < 16) {
                    const std::string kind = current->declaration().name();
                    if (kind == "IfcClassification") {
                        if (!has_class_name) has_class_name = get_optional_string_attr(current, "Name", classification_name);
                        if (!has_source) has_source = get_optional_string_attr(current, "Source", source);
                        if (!has_edition) has_edition = get_optional_string_attr(current, "Edition", edition);
                        if (!has_date) has_date = get_optional_string_attr(current, "EditionDate", edition_date);
                        if (!has_desc) has_desc = get_optional_string_attr(current, "Description", description);
                        break;
                    }
                    if (kind == "IfcClassificationReference") {
                        if (!has_id) has_id = get_optional_string_attr(current, "Identification", identification);
                        if (!has_id) has_id = get_optional_string_attr(current, "ItemReference", identification);
                        if (!has_name) has_name = get_optional_string_attr(current, "Name", name);
                        if (!has_loc) has_loc = get_optional_string_attr(current, "Location", location);
                        if (!has_desc) has_desc = get_optional_string_attr(current, "Description", description);
                        if (!has_source) has_source = get_optional_string_attr(current, "Source", source);
                        if (!has_edition) has_edition = get_optional_string_attr(current, "Edition", edition);
                        auto* next = get_entity_attr(current, "ReferencedSource");
                        if (!next) break;
                        current = next->as<IfcUtil::IfcBaseEntity>();
                        continue;
                    }
                    if (kind == "IfcClassificationNotation") {
                        if (!has_id) has_id = get_optional_string_attr(current, "Notation", identification);
                        break;
                    }
                    break;
                }

                if (!first) json << ",";
                first = false;
                json << "{\"id\":" << ref_id
                     << ",\"identification\":";
                append_nullable_string(json, has_id, identification);
                json << ",\"name\":";
                append_nullable_string(json, has_name, name);
                json << ",\"source\":";
                append_nullable_string(json, has_source, source);
                json << ",\"edition\":";
                append_nullable_string(json, has_edition, edition);
                json << ",\"edition_date\":";
                append_nullable_string(json, has_date, edition_date);
                json << ",\"location\":";
                append_nullable_string(json, has_loc, location);
                json << ",\"description\":";
                append_nullable_string(json, has_desc, description);
                json << ",\"classification\":";
                append_nullable_string(json, has_class_name, classification_name);
                json << "}";
            }
        }
    } catch (...) {}
    json << "]";
}

void add_relation_group(std::vector<RelationGroupCpp>& groups, const std::string& kind, const std::string& label, IfcUtil::IfcBaseEntity* entity) {
    if (!entity) return;
    RefCpp ref;
    ref.id = entity->id();
    ref.ifc_type = entity->declaration().name();
    ref.name = get_string_attr(entity, "Name");
    for (auto& group : groups) {
        if (group.kind == kind && group.label == label) {
            for (const auto& existing : group.entities) {
                if (existing.id == ref.id) return;
            }
            group.entities.push_back(ref);
            return;
        }
    }
    RelationGroupCpp group;
    group.kind = kind;
    group.label = label;
    group.entities.push_back(ref);
    groups.push_back(group);
}

void collect_relations(std::vector<RelationGroupCpp>& groups, IfcModel* model, unsigned target_id) {
    try {
        auto spatial = model->file->instances_by_type("IfcRelContainedInSpatialStructure");
        if (spatial) {
            for (auto it = spatial->begin(); it != spatial->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingStructure");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (entity_list_contains(rel, "RelatedElements", target_id)) {
                    add_relation_group(groups, "Spatial", "Contained in", relating_entity);
                }
                if (relating_entity && relating_entity->id() == target_id) {
                    for (auto* child : get_entity_list_attr(rel, "RelatedElements")) {
                        add_relation_group(groups, "Spatial", "Contains", child);
                    }
                }
            }
        }
        auto referenced = model->file->instances_by_type("IfcRelReferencedInSpatialStructure");
        if (referenced) {
            for (auto it = referenced->begin(); it != referenced->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingStructure");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (entity_list_contains(rel, "RelatedElements", target_id)) {
                    add_relation_group(groups, "Spatial", "Referenced in", relating_entity);
                }
                if (relating_entity && relating_entity->id() == target_id) {
                    for (auto* child : get_entity_list_attr(rel, "RelatedElements")) {
                        add_relation_group(groups, "Spatial", "References", child);
                    }
                }
            }
        }
        auto scan_decomp = [&](const char* rel_type, const std::string& child_label, const std::string& parent_label) {
            auto rels = model->file->instances_by_type(rel_type);
            if (!rels) return;
            for (auto it = rels->begin(); it != rels->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingObject");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (entity_list_contains(rel, "RelatedObjects", target_id)) {
                    add_relation_group(groups, "Decomposition", parent_label, relating_entity);
                }
                if (relating_entity && relating_entity->id() == target_id) {
                    for (auto* child : get_entity_list_attr(rel, "RelatedObjects")) {
                        add_relation_group(groups, "Decomposition", child_label, child);
                    }
                }
            }
        };
        scan_decomp("IfcRelAggregates", "Aggregates", "Part of");
        scan_decomp("IfcRelNests", "Nests", "Nested in");

        auto types = model->file->instances_by_type("IfcRelDefinesByType");
        if (types) {
            for (auto it = types->begin(); it != types->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingType");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (entity_list_contains(rel, "RelatedObjects", target_id)) {
                    add_relation_group(groups, "Type", "Type", relating_entity);
                }
                if (relating_entity && relating_entity->id() == target_id) {
                    for (auto* child : get_entity_list_attr(rel, "RelatedObjects")) {
                        add_relation_group(groups, "Type", "Occurrences", child);
                    }
                }
            }
        }

        auto connects = model->file->instances_by_type("IfcRelConnectsElements");
        if (connects) {
            for (auto it = connects->begin(); it != connects->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingElement");
                auto* related = get_entity_attr(rel, "RelatedElement");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                auto* related_entity = related ? related->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!relating_entity && !related_entity) continue;
                std::string label = rel->declaration().name() == "IfcRelConnectsPathElements" ? "Connects Path Elements" : "Connects Elements";
                if (relating_entity && relating_entity->id() == target_id && related_entity) {
                    add_relation_group(groups, label, label, related_entity);
                }
                if (related_entity && related_entity->id() == target_id && relating_entity) {
                    add_relation_group(groups, label, label, relating_entity);
                }
            }
        }

        auto voids = model->file->instances_by_type("IfcRelVoidsElement");
        if (voids) {
            for (auto it = voids->begin(); it != voids->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingBuildingElement");
                auto* related = get_entity_attr(rel, "RelatedOpeningElement");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                auto* related_entity = related ? related->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (relating_entity && relating_entity->id() == target_id) {
                    add_relation_group(groups, "Openings", "Has opening", related_entity);
                }
                if (related_entity && related_entity->id() == target_id) {
                    add_relation_group(groups, "Openings", "Voids", relating_entity);
                }
            }
        }

        auto fills = model->file->instances_by_type("IfcRelFillsElement");
        if (fills) {
            for (auto it = fills->begin(); it != fills->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingOpeningElement");
                auto* related = get_entity_attr(rel, "RelatedBuildingElement");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                auto* related_entity = related ? related->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (relating_entity && relating_entity->id() == target_id) {
                    add_relation_group(groups, "Openings", "Filled by", related_entity);
                }
                if (related_entity && related_entity->id() == target_id) {
                    add_relation_group(groups, "Openings", "Fills", relating_entity);
                }
            }
        }

        auto groups_rel = model->file->instances_by_type("IfcRelAssignsToGroup");
        if (groups_rel) {
            for (auto it = groups_rel->begin(); it != groups_rel->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                auto* relating = get_entity_attr(rel, "RelatingGroup");
                auto* relating_entity = relating ? relating->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (entity_list_contains(rel, "RelatedObjects", target_id)) {
                    add_relation_group(groups, "Groups", "Assigned to group", relating_entity);
                }
                if (relating_entity && relating_entity->id() == target_id) {
                    for (auto* child : get_entity_list_attr(rel, "RelatedObjects")) {
                        add_relation_group(groups, "Groups", "Contains", child);
                    }
                }
            }
        }

        auto docs = model->file->instances_by_type("IfcRelAssociatesDocument");
        if (docs) {
            for (auto it = docs->begin(); it != docs->end(); ++it) {
                auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
                if (!rel) continue;
                if (!entity_list_contains(rel, "RelatedObjects", target_id)) continue;
                auto* doc = get_entity_attr(rel, "RelatingDocument");
                auto* doc_entity = doc ? doc->as<IfcUtil::IfcBaseEntity>() : nullptr;
                add_relation_group(groups, "Documents", "Document", doc_entity);
            }
        }
    } catch (...) {}
}

void append_relations_json(std::ostringstream& json, IfcModel* model, unsigned target_id) {
    std::vector<RelationGroupCpp> groups;
    collect_relations(groups, model, target_id);
    json << "[";
    for (size_t i = 0; i < groups.size(); ++i) {
        if (i > 0) json << ",";
        json << "{\"kind\":";
        append_json_escaped(json, groups[i].kind);
        json << ",\"label\":";
        append_json_escaped(json, groups[i].label);
        json << ",\"entities\":[";
        for (size_t j = 0; j < groups[i].entities.size(); ++j) {
            if (j > 0) json << ",";
            const auto& ref = groups[i].entities[j];
            json << "{\"id\":" << ref.id << ",\"ifc_type\":";
            append_json_escaped(json, ref.ifc_type);
            json << ",\"name\":";
            append_json_escaped(json, ref.name);
            json << "}";
        }
        json << "]}";
    }
    json << "]";
}

bool find_type_object(IfcModel* model, unsigned target_id, IfcUtil::IfcBaseEntity*& out_type) {
    out_type = nullptr;
    try {
        auto rels = model->file->instances_by_type("IfcRelDefinesByType");
        if (!rels) return false;
        for (auto it = rels->begin(); it != rels->end(); ++it) {
            auto* rel = (*it) ? (*it)->as<IfcUtil::IfcBaseEntity>() : nullptr;
            if (!rel) continue;
            if (!entity_list_contains(rel, "RelatedObjects", target_id)) continue;
            auto* type_ref = get_entity_attr(rel, "RelatingType");
            if (type_ref) {
                out_type = type_ref->as<IfcUtil::IfcBaseEntity>();
                if (out_type) return true;
            }
        }
    } catch (...) {}
    return false;
}

struct Mat4 {
    double m[16];
};

Mat4 mat_identity() {
    Mat4 r{};
    for (int i = 0; i < 16; ++i) r.m[i] = 0.0;
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0;
    return r;
}

Mat4 mat_mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            double sum = 0.0;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            }
            r.m[col * 4 + row] = sum;
        }
    }
    return r;
}

std::array<double, 3> vec_sub(const std::array<double, 3>& a, const std::array<double, 3>& b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

double vec_dot(const std::array<double, 3>& a, const std::array<double, 3>& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

std::array<double, 3> vec_cross(const std::array<double, 3>& a, const std::array<double, 3>& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

std::array<double, 3> vec_norm(const std::array<double, 3>& a) {
    double len = std::sqrt(vec_dot(a, a));
    if (len < 1e-12) return {0.0, 0.0, 0.0};
    return {a[0] / len, a[1] / len, a[2] / len};
}

std::array<double, 3> cartesian_point(IfcUtil::IfcBaseEntity* point, const std::array<double, 3>& fallback) {
    if (!point) return fallback;
    auto coords = get_double_list_attr(point, "Coordinates");
    return {coords.size() > 0 ? coords[0] : fallback[0], coords.size() > 1 ? coords[1] : fallback[1], coords.size() > 2 ? coords[2] : fallback[2]};
}

std::array<double, 3> direction_ratios(IfcUtil::IfcBaseEntity* direction, const std::array<double, 3>& fallback) {
    if (!direction) return fallback;
    auto coords = get_double_list_attr(direction, "DirectionRatios");
    return {coords.size() > 0 ? coords[0] : fallback[0], coords.size() > 1 ? coords[1] : fallback[1], coords.size() > 2 ? coords[2] : fallback[2]};
}

Mat4 placement_matrix_from_axis(IfcUtil::IfcBaseEntity* axis_placement) {
    Mat4 r = mat_identity();
    if (!axis_placement) return r;
    auto* loc_ref = get_entity_attr(axis_placement, "Location");
    auto* loc = loc_ref ? loc_ref->as<IfcUtil::IfcBaseEntity>() : nullptr;
    auto origin = cartesian_point(loc, {0.0, 0.0, 0.0});
    auto* axis_ref = get_entity_attr(axis_placement, "Axis");
    auto* ref_dir_ref = get_entity_attr(axis_placement, "RefDirection");
    auto z = vec_norm(direction_ratios(axis_ref ? axis_ref->as<IfcUtil::IfcBaseEntity>() : nullptr, {0.0, 0.0, 1.0}));
    if (z[0] == 0.0 && z[1] == 0.0 && z[2] == 0.0) z = {0.0, 0.0, 1.0};
    auto x0 = vec_norm(direction_ratios(ref_dir_ref ? ref_dir_ref->as<IfcUtil::IfcBaseEntity>() : nullptr, {1.0, 0.0, 0.0}));
    if (x0[0] == 0.0 && x0[1] == 0.0 && x0[2] == 0.0) x0 = {1.0, 0.0, 0.0};
    auto x = vec_norm(vec_sub(x0, {z[0] * vec_dot(x0, z), z[1] * vec_dot(x0, z), z[2] * vec_dot(x0, z)}));
    if (x[0] == 0.0 && x[1] == 0.0 && x[2] == 0.0) x = {1.0, 0.0, 0.0};
    auto y = vec_norm(vec_cross(z, x));
    // Column-major matrix (same convention as geometry extraction).
    r.m[0] = x[0]; r.m[1] = x[1]; r.m[2] = x[2]; r.m[3] = 0.0;
    r.m[4] = y[0]; r.m[5] = y[1]; r.m[6] = y[2]; r.m[7] = 0.0;
    r.m[8] = z[0]; r.m[9] = z[1]; r.m[10] = z[2]; r.m[11] = 0.0;
    r.m[12] = origin[0]; r.m[13] = origin[1]; r.m[14] = origin[2]; r.m[15] = 1.0;
    return r;
}

Mat4 resolve_placement(IfcUtil::IfcBaseEntity* placement, int depth = 0) {
    Mat4 identity = mat_identity();
    if (!placement || depth > 32) return identity;
    const std::string kind = placement->declaration().name();
    if (kind == "IfcLocalPlacement") {
        Mat4 parent = identity;
        auto* rel_to = get_entity_attr(placement, "PlacementRelTo");
        if (rel_to) {
            auto* rel_entity = rel_to->as<IfcUtil::IfcBaseEntity>();
            if (rel_entity) parent = resolve_placement(rel_entity, depth + 1);
        }
        Mat4 local = identity;
        auto* relative = get_entity_attr(placement, "RelativePlacement");
        if (relative) {
            auto* relative_entity = relative->as<IfcUtil::IfcBaseEntity>();
            if (relative_entity) local = placement_matrix_from_axis(relative_entity);
        }
        return mat_mul(parent, local);
    }
    if (kind == "IfcAxis2Placement3D" || kind == "IfcAxis2Placement2D") {
        return placement_matrix_from_axis(placement);
    }
    return identity;
}

bool append_placement_json(std::ostringstream& json, IfcUtil::IfcBaseEntity* entity) {
    auto* placement_ref = get_entity_attr(entity, "ObjectPlacement");
    auto* placement = placement_ref ? placement_ref->as<IfcUtil::IfcBaseEntity>() : nullptr;
    if (!placement) return false;
    Mat4 world = resolve_placement(placement);
    Mat4 local = mat_identity();
    auto* relative = get_entity_attr(placement, "RelativePlacement");
    if (relative) {
        auto* relative_entity = relative->as<IfcUtil::IfcBaseEntity>();
        if (relative_entity) local = placement_matrix_from_axis(relative_entity);
    }
    if (placement->declaration().name() == "IfcAxis2Placement3D") local = world;

    std::array<double, 3> local_origin = {local.m[12], local.m[13], local.m[14]};
    std::array<double, 3> world_origin = {world.m[12], world.m[13], world.m[14]};
    std::array<double, 3> axis = {world.m[8], world.m[9], world.m[10]};
    std::array<double, 3> ref_dir = {world.m[0], world.m[1], world.m[2]};

    json << "{\"placement_id\":" << placement->id() << ",\"local_origin\":["
         << local_origin[0] << "," << local_origin[1] << "," << local_origin[2]
         << "],\"world_origin\":[" << world_origin[0] << "," << world_origin[1] << "," << world_origin[2]
         << "],\"axis\":[" << axis[0] << "," << axis[1] << "," << axis[2]
         << "],\"ref_direction\":[" << ref_dir[0] << "," << ref_dir[1] << "," << ref_dir[2]
         << "],\"world_matrix\":[";
    for (int i = 0; i < 16; ++i) {
        if (i > 0) json << ",";
        json << world.m[i];
    }
    json << "]}";
    return true;
}

} // namespace
#endif

char* ifc_entity_details(IfcModelHandle handle, IfcEntityId id, int* out_len) {
#ifdef IFC_OPENSHELL_AVAILABLE
    auto write_json = [&](const std::string& json_str) {
        *out_len = (int)json_str.length();
        char* result = new char[*out_len + 1];
        memcpy(result, json_str.c_str(), *out_len + 1);
        return result;
    };

    if (!handle) return write_json("{\"warning\":\"IfcOpenShell model is not available\"}");
    IfcModel* model = static_cast<IfcModel*>(handle);
    if (!model->initialized || !model->file) {
        return write_json("{\"warning\":\"IfcOpenShell model is not initialized\"}");
    }
    try {
        auto target = model->file->instance_by_id(static_cast<int>(id));
        if (!target) return write_json("{}");
        auto* entity = target->as<IfcUtil::IfcBaseEntity>();
        if (!entity) return write_json("{}");

        std::vector<UnitInfoCpp> project_units = collect_project_units(model);

        std::ostringstream json;
        json << "{\"entity\":";
        append_entity_info_json(json, entity);

        json << ",\"project_units\":[";
        for (size_t i = 0; i < project_units.size(); ++i) {
            if (i > 0) json << ",";
            append_unit_json(json, project_units[i]);
        }
        json << "]";

        json << ",\"property_sets\":";
        append_rel_property_sets_json(json, model, entity->id());

        json << ",\"type_object\":";
        IfcUtil::IfcBaseEntity* type_entity = nullptr;
        if (find_type_object(model, entity->id(), type_entity) && type_entity) {
            json << "{\"entity\":";
            append_entity_info_json(json, type_entity);
            json << ",\"property_sets\":";
            append_type_property_sets_json(json, type_entity);
            json << "}";
        } else {
            json << "null";
        }

        json << ",\"materials\":";
        append_materials_json(json, model, entity->id());

        json << ",\"classifications\":";
        append_classifications_json(json, model, entity->id());

        json << ",\"relations\":";
        append_relations_json(json, model, entity->id());

        json << ",\"placement\":";
        if (!append_placement_json(json, entity)) json << "null";

        json << ",\"warning\":null}";
        return write_json(json.str());
    } catch (const std::exception& e) {
        std::cerr << "[IFC] Exception in ifc_entity_details: " << e.what() << std::endl;
        return write_json("{\"warning\":\"Failed to extract entity details\"}");
    } catch (...) {
        return write_json("{\"warning\":\"Failed to extract entity details\"}");
    }
#else
    (void)handle;
    (void)id;
    const std::string json = "{\"warning\":\"IfcOpenShell is not available in this build; detailed properties are limited\"}";
    *out_len = (int)json.length();
    char* result = new char[*out_len + 1];
    memcpy(result, json.c_str(), *out_len + 1);
    return result;
#endif
}

char* ifc_geometry_extract(IfcModelHandle handle, IfcEntityId entity_id, int* out_len) {
    const char* placeholder = "{\"vertices\":[],\"indices\":[],\"entity_id\":0}";
    *out_len = strlen(placeholder);
    char* result = new char[*out_len + 1];
    memcpy(result, placeholder, *out_len + 1);
    (void)handle;
    (void)entity_id;
    return result;
}

void ifc_geometry_free(char* json) {
    delete[] json;
}

char* ifc_extract_all_geometry(IfcModelHandle handle, int* out_len) {
#ifdef IFC_OPENSHELL_AVAILABLE
    if (!handle) {
        const char* empty = "[]";
        *out_len = strlen(empty);
        char* result = new char[*out_len + 1];
        memcpy(result, empty, *out_len + 1);
        return result;
    }

    IfcModel* model = static_cast<IfcModel*>(handle);
    if (!model->initialized || !model->file) {
        const char* empty = "[]";
        *out_len = strlen(empty);
        char* result = new char[*out_len + 1];
        memcpy(result, empty, *out_len + 1);
        return result;
    }

    try {
        ifcopenshell::geometry::Settings settings;
        settings.get<ifcopenshell::geometry::settings::MesherLinearDeflection>().value = 0.001;
        settings.get<ifcopenshell::geometry::settings::MesherAngularDeflection>().value = 30.0;
        // The OCCT mesher only emits normals when vertices are NOT welded
        // (OpenCascadeConversionResult.cpp: calculate_normals is gated on
        // WeldVertices). Welded vertices share normals between faces, so no
        // normals are emitted here and the renderer averages them instead -
        // which soft-shades flat faceted geometry and makes elements look
        // inflated. Rendering wants per-corner normals, so keep them unwelded.
        settings.get<ifcopenshell::geometry::settings::WeldVertices>().value = false;

        auto kernel = std::make_unique<IfcGeom::OpenCascadeKernel>(settings);
        std::vector<IfcGeom::filter_t> filters;

        IfcGeom::Iterator iterator(std::move(kernel), settings, model->file.get(), filters, 1);

        if (!iterator.initialize()) {
            std::cerr << "[IFC] Iterator initialization failed" << std::endl;
            const char* empty = "[]";
            *out_len = strlen(empty);
            char* result = new char[*out_len + 1];
            memcpy(result, empty, *out_len + 1);
            return result;
        }

        std::ostringstream json;
        json << "[";
        bool first = true;

        do {
            IfcGeom::Element* element = iterator.get();
            if (!element) continue;

            auto* tri_element = dynamic_cast<IfcGeom::TriangulationElement*>(element);
            if (!tri_element) continue;

            const auto& geom = tri_element->geometry();
            const auto& verts = geom.verts();
            const auto& faces = geom.faces();
            const auto& normals = geom.normals();

            if (verts.empty() || faces.empty()) continue;

            const auto& matrix = element->transformation().data();

            if (!first) json << ",";
            first = false;

            json << "{";
            json << "\"entity_id\":" << element->id() << ",";
            json << "\"entity_type\":\"" << element->type() << "\",";
            json << "\"entity_name\":\"" << element->name() << "\",";

            json << "\"matrix\":[";
            if (matrix) {
                const auto& m = matrix->ccomponents();
                const double* m_data = m.data();
                for (int i = 0; i < 16; i++) {
                    if (i > 0) json << ",";
                    json << m_data[i];
                }
            } else {
                json << "1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1";
            }
            json << "],";

            json << "\"vertices\":[";
            for (size_t i = 0; i < verts.size(); i++) {
                if (i > 0) json << ",";
                json << static_cast<float>(verts[i]);
            }
            json << "],";

            json << "\"indices\":[";
            for (size_t i = 0; i < faces.size(); i++) {
                if (i > 0) json << ",";
                json << faces[i];
            }
            json << "],";

            json << "\"normals\":[";
            for (size_t i = 0; i < normals.size(); i++) {
                if (i > 0) json << ",";
                json << static_cast<float>(normals[i]);
            }
            json << "]";

            json << "}";

        } while (iterator.next());

        json << "]";

        std::string json_str = json.str();
        *out_len = json_str.length();
        char* result = new char[*out_len + 1];
        memcpy(result, json_str.c_str(), *out_len + 1);
        return result;

    } catch (const std::exception& e) {
        std::cerr << "[IFC] Exception extracting geometry: " << e.what() << std::endl;
        const char* empty = "[]";
        *out_len = strlen(empty);
        char* result = new char[*out_len + 1];
        memcpy(result, empty, *out_len + 1);
        return result;
    }
#else
    (void)handle;
    const char* empty = "[]";
    *out_len = strlen(empty);
    char* result = new char[*out_len + 1];
    memcpy(result, empty, *out_len + 1);
    return result;
#endif
}

} // extern "C"
