use crate::models::{EntityDetails, MaterialLayer, Property, PropertySet, UnitInfo};

fn make_unit(unit_type: &str, symbol: &str, si_factor: f64, name: &str) -> UnitInfo {
    UnitInfo {
        unit_type: unit_type.to_string(),
        symbol: symbol.to_string(),
        si_factor,
        name: Some(name.to_string()),
        prefix: None,
    }
}

/// Fallback SI units used when the IFC file does not define a unit assignment.
pub fn default_project_units() -> Vec<UnitInfo> {
    vec![
        make_unit("LENGTHUNIT", "m", 1.0, "METRE"),
        make_unit("AREAUNIT", "m²", 1.0, "SQUARE_METRE"),
        make_unit("VOLUMEUNIT", "m³", 1.0, "CUBIC_METRE"),
        make_unit("PLANEANGLEUNIT", "rad", 1.0, "RADIAN"),
        make_unit("MASSUNIT", "kg", 1.0, "KILOGRAM"),
        make_unit("TIMEUNIT", "s", 1.0, "SECOND"),
    ]
}

/// Parse a numeric string extracted from IFC/STEP.
pub fn parse_numeric(raw: &str) -> Option<f64> {
    let trimmed = raw.trim();
    if trimmed.is_empty() || trimmed.starts_with('(') {
        return None;
    }
    let candidate = trimmed.strip_suffix('.').unwrap_or(trimmed);
    candidate.parse::<f64>().ok()
}

/// Infer the IFC unit type from a property/quantity/attribute measure type.
pub fn unit_type_for_value_type(value_type: &str) -> Option<&'static str> {
    let vt = value_type.to_ascii_lowercase();
    if vt.is_empty() {
        return None;
    }
    // Plain scalar/text types do not carry a unit.
    if vt == "real"
        || vt == "integer"
        || vt == "boolean"
        || vt == "logical"
        || vt == "string"
        || vt == "binary"
        || vt == "number"
        || vt == "ifcboolean"
        || vt == "ifcinteger"
        || vt == "ifcreal"
        || vt == "ifclabel"
        || vt == "ifctext"
        || vt == "ifcidentifier"
        || vt == "ifcgloballyuniqueid"
        || vt == "ifcdate"
        || vt == "ifcdatetime"
        || vt == "ifctime"
        || vt == "ifctimestamp"
    {
        return None;
    }
    if vt.contains("quantitylength")
        || vt.contains("lengthmeasure")
        || vt.contains("positivelengthmeasure")
        || vt.contains("nonnegativelengthmeasure")
    {
        return Some("LENGTHUNIT");
    }
    if vt.contains("quantityarea") || vt.contains("areameasure") {
        return Some("AREAUNIT");
    }
    if vt.contains("quantityvolume") || vt.contains("volumemeasure") {
        return Some("VOLUMEUNIT");
    }
    if vt.contains("quantityweight") || vt.contains("massmeasure") {
        return Some("MASSUNIT");
    }
    if vt.contains("quantitytime") || vt.contains("timemeasure") || vt.contains("duration") {
        return Some("TIMEUNIT");
    }
    if vt.contains("planeangle") || vt.contains("angular") || vt.contains("angle") {
        return Some("PLANEANGLEUNIT");
    }
    if vt.contains("temperature") {
        return Some("THERMODYNAMICTEMPERATUREUNIT");
    }
    None
}

pub fn resolve_unit(
    project_units: &[UnitInfo],
    explicit: Option<&UnitInfo>,
    value_type: &str,
) -> Option<UnitInfo> {
    if let Some(unit) = explicit {
        if !unit.symbol.is_empty() || unit.si_factor != 0.0 {
            return Some(unit.clone());
        }
    }
    let unit_type = unit_type_for_value_type(value_type)?;
    project_units
        .iter()
        .find(|u| u.unit_type.eq_ignore_ascii_case(unit_type))
        .cloned()
}

pub fn normalize_property(prop: &mut Property, project_units: &[UnitInfo]) {
    if let Some(unit) = resolve_unit(project_units, prop.unit.as_ref(), &prop.value_type) {
        prop.unit = Some(unit);
    }
    prop.numeric = parse_numeric(&prop.value);
    for child in &mut prop.children {
        normalize_property(child, project_units);
    }
}

pub fn normalize_property_set(set: &mut PropertySet, project_units: &[UnitInfo]) {
    for prop in &mut set.properties {
        normalize_property(prop, project_units);
    }
}

pub fn normalize_material_layer(layer: &mut MaterialLayer, project_units: &[UnitInfo]) {
    if let Some(thickness) = layer.thickness.as_mut() {
        thickness.numeric = parse_numeric(&thickness.raw);
        if thickness.unit.is_none() {
            thickness.unit = project_units
                .iter()
                .find(|u| u.unit_type.eq_ignore_ascii_case("LENGTHUNIT"))
                .cloned();
        }
    }
}

/// Normalize units and numeric values for all values in entity details.
pub fn normalize_details(details: &mut EntityDetails) {
    if details.project_units.is_empty() {
        details.project_units = default_project_units();
    }
    let project_units = details.project_units.clone();

    for attr in &mut details.entity.attributes {
        if let Some(unit) = resolve_unit(&project_units, attr.unit.as_ref(), &attr.value_type) {
            attr.unit = Some(unit);
        }
    }
    for set in &mut details.property_sets {
        normalize_property_set(set, &project_units);
    }
    if let Some(type_object) = details.type_object.as_mut() {
        for attr in &mut type_object.entity.attributes {
            if let Some(unit) = resolve_unit(&project_units, attr.unit.as_ref(), &attr.value_type) {
                attr.unit = Some(unit);
            }
        }
        for set in &mut type_object.property_sets {
            normalize_property_set(set, &project_units);
        }
    }
    for material in &mut details.materials {
        for layer in &mut material.layers {
            normalize_material_layer(layer, &project_units);
        }
    }
}

/// Format a numeric value with grouping and up to four fractional digits.
pub fn format_number(value: f64) -> String {
    let negative = value < 0.0;
    let scaled = (value.abs() * 10000.0).round() as i64;
    let int_part = scaled / 10000;
    let frac_part = scaled % 10000;
    let int_str = int_part.to_string();
    let mut grouped = String::new();
    for (idx, ch) in int_str.chars().rev().enumerate() {
        if idx > 0 && idx % 3 == 0 {
            grouped.push(' ');
        }
        grouped.push(ch);
    }
    let grouped: String = grouped.chars().rev().collect();
    let frac_str = format!("{:04}", frac_part);
    let frac_trimmed = frac_str.trim_end_matches('0');
    let mut result = String::new();
    if negative && scaled != 0 {
        result.push('-');
    }
    result.push_str(&grouped);
    if !frac_trimmed.is_empty() {
        result.push('.');
        result.push_str(frac_trimmed);
    }
    result
}

/// Format a value with its display unit symbol.
pub fn format_measure(value: f64, unit: Option<&UnitInfo>) -> String {
    let number = format_number(value);
    match unit {
        Some(u) if !u.symbol.is_empty() => format!("{} {}", number, u.symbol),
        _ => number,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_ifc_numbers() {
        assert_eq!(parse_numeric("3000."), Some(3000.0));
        assert_eq!(parse_numeric("12.5"), Some(12.5));
        assert_eq!(parse_numeric(""), None);
        assert_eq!(parse_numeric("true"), None);
    }

    #[test]
    fn validates_measure_units() {
        assert_eq!(unit_type_for_value_type("IfcLengthMeasure"), Some("LENGTHUNIT"));
        assert_eq!(unit_type_for_value_type("IfcQuantityArea"), Some("AREAUNIT"));
        assert_eq!(unit_type_for_value_type("IfcQuantityVolume"), Some("VOLUMEUNIT"));
        assert_eq!(unit_type_for_value_type("IfcPlaneAngleMeasure"), Some("PLANEANGLEUNIT"));
        assert_eq!(unit_type_for_value_type("IfcLabel"), None);
    }

    #[test]
    fn formats_numbers_and_units() {
        assert_eq!(format_number(3000.0), "3 000");
        assert_eq!(format_number(0.50953), "0.5095");
        let mm = make_unit("LENGTHUNIT", "mm", 0.001, "METRE");
        assert_eq!(format_measure(3000.0, Some(&mm)), "3 000 mm");
    }
}
