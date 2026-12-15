use serde::{Deserialize, Serialize};

/// Display unit resolved from the IFC project unit assignment or from an
/// explicit unit on a property / quantity / material layer.
#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct UnitInfo {
    /// IFC unit type, e.g. `LENGTHUNIT`, `AREAUNIT`, `PLANEANGLEUNIT`.
    pub unit_type: String,
    /// Display symbol, e.g. `mm`, `m²`, `°`.
    pub symbol: String,
    /// Conversion factor from this unit to the SI base unit (metres, m², ...).
    pub si_factor: f64,
    /// IFC unit name, e.g. `METRE`, `DEGREE`.
    pub name: Option<String>,
    /// IFC SI prefix, e.g. `MILLI`.
    pub prefix: Option<String>,
}

/// A property set (`IfcPropertySet`) or quantity set (`IfcElementQuantity`)
/// associated with an element via `IfcRelDefinesByProperties` or attached
/// directly to an element type via `HasPropertySets`.
#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct PropertySet {
    pub name: String,
    pub definition_type: String,
    pub properties: Vec<Property>,
}

/// A single property or quantity inside a property set / quantity set.
#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct Property {
    pub name: String,
    /// Raw textual value as extracted from IFC.
    pub value: String,
    /// IFC measure / quantity / property value type.
    pub value_type: String,
    /// Parsed numeric value when the raw value is numeric.
    pub numeric: Option<f64>,
    /// Effective display unit (explicit or resolved from the project units).
    pub unit: Option<UnitInfo>,
    /// Nested properties for complex / bounded / list properties.
    pub children: Vec<Property>,
}

/// A numeric-ish value with its unit, used for material layer thicknesses.
#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct MeasureValue {
    pub raw: String,
    pub numeric: Option<f64>,
    pub unit: Option<UnitInfo>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct EntityRef {
    pub id: u64,
    pub ifc_type: String,
    pub name: String,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct EntityAttribute {
    pub name: String,
    pub value: String,
    pub value_type: String,
    pub unit: Option<UnitInfo>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct EntityInfo {
    pub id: u64,
    pub ifc_type: String,
    pub global_id: String,
    pub name: Option<String>,
    pub description: Option<String>,
    pub object_type: Option<String>,
    pub tag: Option<String>,
    pub predefined_type: Option<String>,
    pub attributes: Vec<EntityAttribute>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct TypeObjectInfo {
    pub entity: EntityInfo,
    pub property_sets: Vec<PropertySet>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct MaterialLayer {
    pub name: String,
    pub thickness: Option<MeasureValue>,
    pub category: Option<String>,
    pub is_ventilated: Option<bool>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct MaterialInfo {
    pub name: String,
    /// IFC type of the material definition, e.g. `IfcMaterialLayerSetUsage`.
    pub kind: String,
    pub category: Option<String>,
    pub description: Option<String>,
    pub layers: Vec<MaterialLayer>,
    pub profiles: Vec<String>,
    pub constituents: Vec<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct ClassificationInfo {
    pub id: u64,
    pub identification: Option<String>,
    pub name: Option<String>,
    pub source: Option<String>,
    pub edition: Option<String>,
    pub edition_date: Option<String>,
    pub location: Option<String>,
    pub description: Option<String>,
    /// Name of the top-level `IfcClassification` in the reference chain.
    pub classification: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct RelationGroup {
    pub kind: String,
    pub label: String,
    pub entities: Vec<EntityRef>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct PlacementInfo {
    pub placement_id: u64,
    pub local_origin: [f64; 3],
    pub world_origin: [f64; 3],
    pub axis: [f64; 3],
    pub ref_direction: [f64; 3],
    pub world_matrix: [f64; 16],
}

impl Default for PlacementInfo {
    fn default() -> Self {
        Self {
            placement_id: 0,
            local_origin: [0.0; 3],
            world_origin: [0.0; 3],
            axis: [0.0, 0.0, 1.0],
            ref_direction: [1.0, 0.0, 0.0],
            world_matrix: [
                1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0,
                1.0,
            ],
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct EntityDetails {
    pub entity: EntityInfo,
    pub project_units: Vec<UnitInfo>,
    pub property_sets: Vec<PropertySet>,
    pub type_object: Option<TypeObjectInfo>,
    pub materials: Vec<MaterialInfo>,
    pub classifications: Vec<ClassificationInfo>,
    pub relations: Vec<RelationGroup>,
    pub placement: Option<PlacementInfo>,
    /// Spatial path from IfcProject to the element (filled by Rust from the hierarchy).
    pub spatial_path: Vec<EntityRef>,
    /// Warning shown in the panel when IfcOpenShell is unavailable.
    pub warning: Option<String>,
}
