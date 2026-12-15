use crate::models::{
    EntityAttribute, EntityDetails, EntityInfo, EntityRef, EntitySnapshot, PropertySet, TreeNode,
};
use crate::state::get_state;

#[tauri::command]
pub fn get_entity_count() -> Result<usize, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    Ok(guard.entities.len())
}

#[tauri::command]
pub fn get_entity_by_id(entity_id: u64) -> Result<EntitySnapshot, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    guard.entities.get(&entity_id).cloned()
        .ok_or_else(|| format!("Entity not found: {}", entity_id))
}

/// Property sets (IfcPropertySet) and quantities (IfcElementQuantity)
/// attached to the entity via IfcRelDefinesByProperties.
/// Results are cached per entity; returns an empty list when the
/// model was not opened through IfcOpenShell.
#[tauri::command]
pub fn get_entity_property_sets(entity_id: u64) -> Result<Vec<PropertySet>, String> {
    let app = get_state();
    let mut guard = app.model.lock().map_err(|e| e.to_string())?;

    if let Some(cached) = guard.property_sets_cache.get(&entity_id) {
        return Ok(cached.clone());
    }

    let property_sets = match &guard.ifc_model {
        Some(model) => model.entity_property_sets(entity_id),
        None => Vec::new(),
    };

    guard.property_sets_cache.insert(entity_id, property_sets.clone());
    Ok(property_sets)
}

fn attr_value(attrs: &[(String, String)], name: &str) -> Option<String> {
    attrs
        .iter()
        .find(|(k, _)| k.eq_ignore_ascii_case(name))
        .map(|(_, v)| v.clone())
        .filter(|v| !v.is_empty() && v != "$")
}

fn snapshot_entity_info(snapshot: &EntitySnapshot) -> EntityInfo {
    EntityInfo {
        id: snapshot.id,
        ifc_type: format!("{:?}", snapshot.ifc_type.0),
        global_id: snapshot.global_id.clone(),
        name: snapshot.name.clone(),
        description: snapshot.description.clone(),
        object_type: attr_value(&snapshot.attributes, "ObjectType"),
        tag: attr_value(&snapshot.attributes, "Tag"),
        predefined_type: attr_value(&snapshot.attributes, "PredefinedType")
            .map(|v| v.trim_matches('.').to_ascii_uppercase()),
        attributes: snapshot
            .attributes
            .iter()
            .map(|(name, value)| EntityAttribute {
                name: name.clone(),
                value: value.clone(),
                value_type: String::new(),
                unit: None,
            })
            .collect(),
    }
}

fn collect_spatial_path(node: &TreeNode, target_id: u64, path: &mut Vec<EntityRef>) -> bool {
    path.push(EntityRef {
        id: node.id,
        ifc_type: node.ifc_type.clone(),
        name: node.name.clone(),
    });
    if node.id == target_id {
        return true;
    }
    for child in &node.children {
        if collect_spatial_path(child, target_id, path) {
            return true;
        }
    }
    path.pop();
    false
}

fn build_spatial_path(root: &Option<TreeNode>, target_id: u64) -> Vec<EntityRef> {
    if let Some(root) = root {
        let mut path = Vec::new();
        if collect_spatial_path(root, target_id, &mut path) {
            return path;
        }
    }
    Vec::new()
}

fn snapshot_details(details: &mut EntityDetails, snapshot: &EntitySnapshot, root: &Option<TreeNode>) {
    details.entity = snapshot_entity_info(snapshot);
    details.spatial_path = build_spatial_path(root, snapshot.id);
}

/// Rich entity details used by the Properties panel: schema attributes,
/// property sets, quantities, type object, materials, classifications,
/// relations and placement.
#[tauri::command]
pub fn get_entity_details(entity_id: u64) -> Result<EntityDetails, String> {
    let app = get_state();
    let mut guard = app.model.lock().map_err(|e| e.to_string())?;

    if let Some(cached) = guard.entity_details_cache.get(&entity_id) {
        return Ok(cached.clone());
    }

    let snapshot = guard.entities.get(&entity_id).cloned();

    let mut details: EntityDetails = {
        if let Some(ifc_model) = guard.ifc_model.as_ref() {
            let mut d = ifc_model.entity_details(entity_id);
            if d.entity.id == 0 || d.entity.ifc_type.is_empty() {
                if let Some(snapshot) = snapshot.as_ref() {
                    let warning = d.warning.take();
                    snapshot_details(&mut d, snapshot, &guard.hierarchy_root);
                    d.warning = warning.or_else(|| {
                        Some("Detailed IFC data is unavailable; showing parser data".to_string())
                    });
                }
            } else if d.spatial_path.is_empty() {
                d.spatial_path = build_spatial_path(&guard.hierarchy_root, entity_id);
            }
            d
        } else {
            let snapshot = snapshot
                .as_ref()
                .ok_or_else(|| format!("Entity not found: {}", entity_id))?;
            let mut d = EntityDetails::default();
            snapshot_details(&mut d, snapshot, &guard.hierarchy_root);
            d.warning = Some(
                "IfcOpenShell is not available; showing limited data from the STEP parser"
                    .to_string(),
            );
            d
        }
    };

    if details.spatial_path.is_empty() {
        details.spatial_path = build_spatial_path(&guard.hierarchy_root, entity_id);
    }
    crate::services::units::normalize_details(&mut details);
    guard.entity_details_cache.insert(entity_id, details.clone());
    Ok(details)
}

#[tauri::command]
pub fn get_hierarchy_root() -> Result<Option<TreeNode>, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    Ok(guard.hierarchy_root.clone())
}

#[tauri::command]
pub fn get_children(entity_id: u64) -> Result<Vec<TreeNode>, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    
    if let Some(root) = &guard.hierarchy_root {
        find_node_and_children(root, entity_id)
            .map(|node| node.children.clone())
            .ok_or_else(|| format!("Node not found: {}", entity_id))
    } else {
        Err("Hierarchy not loaded".to_string())
    }
}

fn find_node_and_children<'a>(node: &'a TreeNode, id: u64) -> Option<&'a TreeNode> {
    if node.id == id { return Some(node); }
    for child in &node.children {
        if let Some(found) = find_node_and_children(child, id) { return Some(found); }
    }
    None
}

#[tauri::command]
pub fn search_entities(query: String) -> Result<Vec<u64>, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    
    let query_lower = query.to_lowercase();
    let results: Vec<u64> = guard.entities.values()
        .filter(|entity| {
            entity.global_id.contains(&query)
                || entity.name.as_ref().map(|n| n.to_lowercase().contains(&query_lower)) == Some(true)
                || entity.description.as_ref().map(|d| d.to_lowercase().contains(&query_lower)) == Some(true)
        })
        .map(|e| e.id)
        .collect();
    
    Ok(results)
}

#[tauri::command]
pub fn get_all_entity_ids() -> Result<Vec<u64>, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    Ok(guard.entities.keys().cloned().collect())
}

#[tauri::command]
pub fn get_all_entities() -> Result<Vec<EntitySnapshot>, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    Ok(guard.entities.values().cloned().collect())
}

#[tauri::command]
pub fn get_entity_types() -> Result<Vec<(String, usize)>, String> {
    let app = get_state();
    let guard = app.model.lock().map_err(|e| e.to_string())?;
    
    let mut type_counts: std::collections::HashMap<String, usize> = std::collections::HashMap::new();
    for entity in guard.entities.values() {
        let type_name = format!("{:?}", entity.ifc_type);
        *type_counts.entry(type_name).or_insert(0) += 1;
    }
    
    let mut results: Vec<(String, usize)> = type_counts.into_iter().collect();
    results.sort_by(|a, b| b.1.cmp(&a.1));
    
    Ok(results)
}
