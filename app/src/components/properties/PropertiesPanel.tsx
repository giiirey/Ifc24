import { useState, useEffect, useRef } from 'react';
import {
  useTauriIPC,
  type EntityDetails,
  type EntityAttribute,
  type PropertyData,
  type PropertySetData,
  type TypeObjectInfo,
} from '../../hooks/useTauriIPC';
import type { MeshItem } from '../../store/modelStore';
import CollapsibleSection from './CollapsibleSection';
import EntityLink from './EntityLink';
import LocationSection from './LocationSection';
import ClassificationSection from './ClassificationSection';
import MaterialsSection from './MaterialsSection';
import RelationsSection from './RelationsSection';
import PropertyTable, { propertyRowsFrom, type TableRow } from './PropertyTable';
import { splitValue } from '../../utils/format';

interface PropertiesPanelProps {
  selectedEntityId: number | null;
  onSelectChange: (id: number | null) => void;
  entities?: Map<number, any>;
  meshes?: Map<number, MeshItem[]>;
}

function filterProperties(properties: PropertyData[], query: string): PropertyData[] {
  if (!query) return properties;
  const result: PropertyData[] = [];
  for (const prop of properties) {
    const children = prop.children ? filterProperties(prop.children, query) : [];
    const selfMatches =
      (prop.name || '').toLowerCase().includes(query) ||
      (prop.value || '').toLowerCase().includes(query) ||
      (prop.value_type || '').toLowerCase().includes(query) ||
      (prop.unit?.symbol || '').toLowerCase().includes(query);
    if (selfMatches || children.length > 0) {
      result.push({
        ...prop,
        children: selfMatches ? prop.children : children,
      });
    }
  }
  return result;
}

function filterSets(sets: PropertySetData[], query: string): PropertySetData[] {
  return sets
    .map((set) => ({
      ...set,
      properties: filterProperties(set.properties, query),
    }))
    .filter(
      (set) =>
        !query ||
        (set.name || '').toLowerCase().includes(query) ||
        (set.definition_type || '').toLowerCase().includes(query) ||
        set.properties.length > 0,
    );
}

function attributeRows(attributes: EntityAttribute[], query: string): TableRow[] {
  return attributes
    .filter(
      (attr) =>
        !query ||
        (attr.name || '').toLowerCase().includes(query) ||
        (attr.value || '').toLowerCase().includes(query) ||
        (attr.unit?.symbol || '').toLowerCase().includes(query),
    )
    .map((attr) => {
      const formatted = splitValue(attr.value, null, attr.unit ?? null);
      return {
        name: attr.name || '—',
        value: formatted.value,
        unit: formatted.unit,
        copyable: true,
      };
    });
}

function identityRows(details: EntityDetails): TableRow[] {
  const entity = details.entity;
  return [
    { name: 'GlobalId', value: entity.global_id || '—', copyable: true },
    { name: 'IfcEntity', value: entity.ifc_type || '—', copyable: true },
    { name: 'Entity Id', value: `#${entity.id}`, copyable: true },
    { name: 'Name', value: entity.name || '—', copyable: true },
    { name: 'Description', value: entity.description || '—', copyable: true },
    { name: 'ObjectType', value: entity.object_type || '—', copyable: true },
    { name: 'Tag', value: entity.tag || '—', copyable: true },
    { name: 'PredefinedType', value: entity.predefined_type || '—', copyable: true },
  ];
}

function typeIdentityRows(typeObject: TypeObjectInfo): TableRow[] {
  const entity = typeObject.entity;
  return [
    { name: 'GlobalId', value: entity.global_id || '—', copyable: true },
    { name: 'IfcEntity', value: entity.ifc_type || '—', copyable: true },
    { name: 'Entity Id', value: `#${entity.id}`, copyable: true },
    { name: 'Name', value: entity.name || '—', copyable: true },
    { name: 'Description', value: entity.description || '—', copyable: true },
    { name: 'ObjectType', value: entity.object_type || '—', copyable: true },
    { name: 'Tag', value: entity.tag || '—', copyable: true },
    { name: 'PredefinedType', value: entity.predefined_type || '—', copyable: true },
  ];
}

function PropertySetsGroups({
  sets,
  loading,
}: {
  sets: PropertySetData[];
  loading: boolean;
}) {
  if (loading) return <p className="section-note">Loading…</p>;
  if (sets.length === 0) return <p className="section-note">None</p>;
  return (
    <>
      {sets.map((set, index) => (
        <CollapsibleSection
          key={`${set.name}-${set.definition_type}-${index}`}
          nested
          title={set.name || 'Unnamed'}
          subtitle={set.definition_type}
          count={set.properties.length}
          defaultOpen
        >
          <PropertyTable rows={propertyRowsFrom(set.properties)} />
        </CollapsibleSection>
      ))}
    </>
  );
}

function TypeSection({
  typeObject,
  query,
  onSelect,
}: {
  typeObject: TypeObjectInfo;
  query: string;
  onSelect: (id: number) => void;
}) {
  const typeEntity = typeObject.entity;
  const typeRef = {
    id: typeEntity.id,
    ifc_type: typeEntity.ifc_type,
    name: typeEntity.name || `#${typeEntity.id}`,
  };
  const sets = filterSets(typeObject.property_sets || [], query);
  return (
    <div className="type-section">
      <div className="type-header">
        <EntityLink entity={typeRef} onSelect={onSelect} />
      </div>
      <PropertyTable rows={typeIdentityRows(typeObject)} />
      <CollapsibleSection
        nested
        title="Type Attributes"
        count={attributeRows(typeEntity.attributes, query).length}
        defaultOpen
      >
        <PropertyTable rows={attributeRows(typeEntity.attributes, query)} />
      </CollapsibleSection>
      {sets.length > 0 && (
        <div className="type-psets">
          <PropertySetsGroups sets={sets} loading={false} />
        </div>
      )}
    </div>
  );
}

function PropertiesPanel({ selectedEntityId, onSelectChange, meshes }: PropertiesPanelProps) {
  const [details, setDetails] = useState<EntityDetails | null>(null);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [filter, setFilter] = useState('');
  const requestRef = useRef(0);
  const ipc = useTauriIPC();

  useEffect(() => {
    if (selectedEntityId === null) {
      requestRef.current += 1;
      setDetails(null);
      setLoading(false);
      setError(null);
      setFilter('');
      return;
    }
    const requestId = ++requestRef.current;
    setLoading(true);
    setError(null);
    setDetails(null);
    setFilter('');
    ipc
      .getEntityDetails(selectedEntityId)
      .then((result) => {
        if (requestRef.current === requestId) {
          setDetails(result);
          setLoading(false);
        }
      })
      .catch((err) => {
        console.warn('[PropertiesPanel] Failed to load entity details:', err);
        if (requestRef.current === requestId) {
          setError(String(err));
          setDetails(null);
          setLoading(false);
        }
      });
  }, [selectedEntityId]);

  const normalizedQuery = filter.trim().toLowerCase();
  const propertySets = details
    ? filterSets(
        details.property_sets.filter((set) => set.definition_type !== 'IfcElementQuantity'),
        normalizedQuery,
      )
    : [];
  const quantities = details
    ? filterSets(
        details.property_sets.filter((set) => set.definition_type === 'IfcElementQuantity'),
        normalizedQuery,
      )
    : [];
  const entityAttributeRows = details
    ? attributeRows(details.entity.attributes, normalizedQuery)
    : [];

  return (
    <div className="properties-panel">
      <div className="panel-header">
        <h2 style={{ fontSize: '13px', fontWeight: 600 }}>Properties</h2>
      </div>

      {selectedEntityId === null ? (
        <div className="no-selection">
          <p style={{ color: 'var(--color-text-muted)', textAlign: 'center', padding: '24px 16px' }}>
            Select an entity from the tree or viewport to view its properties.
          </p>
        </div>
      ) : (
        <div className="properties-content">
          {details && (
            <div className="properties-toolbar">
              <input
                type="text"
                className="properties-search"
                placeholder="Filter properties..."
                value={filter}
                onChange={(event) => setFilter(event.target.value)}
              />
            </div>
          )}

          {details?.warning && (
            <div className="properties-warning" role="alert">
              {details.warning}
            </div>
          )}

          {error && (
            <div className="properties-warning" role="alert">
              Failed to load entity details: {error}
            </div>
          )}

          {loading && !details && (
            <div className="properties-loading">
              <p className="section-note" style={{ padding: '12px 16px' }}>Loading…</p>
            </div>
          )}

          {details && (
            <div key={selectedEntityId}>
              <CollapsibleSection title="Element Specific" defaultOpen>
                <PropertyTable rows={identityRows(details)} />
                <CollapsibleSection
                  nested
                  title="Attributes"
                  count={entityAttributeRows.length}
                  defaultOpen
                >
                  <PropertyTable rows={entityAttributeRows} />
                </CollapsibleSection>
              </CollapsibleSection>

              <CollapsibleSection title="Location" defaultOpen={false}>
                <LocationSection
                  details={details}
                  selectedEntityId={selectedEntityId}
                  meshes={meshes}
                  onSelect={onSelectChange}
                />
              </CollapsibleSection>

              <CollapsibleSection title="Property Sets" count={propertySets.length} defaultOpen={false}>
                <PropertySetsGroups sets={propertySets} loading={loading} />
              </CollapsibleSection>

              <CollapsibleSection title="Quantities" count={quantities.length} defaultOpen={false}>
                <PropertySetsGroups sets={quantities} loading={loading} />
              </CollapsibleSection>

              <CollapsibleSection title="Type" defaultOpen={false}>
                {details.type_object ? (
                  <TypeSection
                    typeObject={details.type_object}
                    query={normalizedQuery}
                    onSelect={onSelectChange}
                  />
                ) : (
                  <p className="section-note">None</p>
                )}
              </CollapsibleSection>

              <CollapsibleSection
                title="Classification"
                count={details.classifications.length}
                defaultOpen={false}
              >
                <ClassificationSection
                  classifications={details.classifications}
                  onSelect={onSelectChange}
                />
              </CollapsibleSection>

              <CollapsibleSection
                title="Materials"
                count={details.materials.length}
                defaultOpen={false}
              >
                <MaterialsSection
                  details={details}
                  selectedEntityId={selectedEntityId}
                  meshes={meshes}
                />
              </CollapsibleSection>

              <CollapsibleSection title="Relations" count={details.relations.length} defaultOpen={false}>
                <RelationsSection relations={details.relations} onSelect={onSelectChange} />
              </CollapsibleSection>
            </div>
          )}
        </div>
      )}
    </div>
  );
}

export default PropertiesPanel;
