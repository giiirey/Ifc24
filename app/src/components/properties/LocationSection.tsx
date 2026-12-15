import type { EntityDetails } from '../../hooks/useTauriIPC';
import type { MeshItem } from '../../store/modelStore';
import EntityLink from './EntityLink';
import PropertyTable, { type TableRow } from './PropertyTable';
import {
  convertMetersToUnit,
  findUnit,
  formatCoords,
  formatNumericWithUnit,
  splitValue,
} from '../../utils/format';

interface LocationSectionProps {
  details: EntityDetails;
  selectedEntityId: number | null;
  meshes?: Map<number, MeshItem[]>;
  onSelect: (id: number) => void;
}

function findQuantity(details: EntityDetails, pattern: RegExp) {
  for (const set of details.property_sets) {
    if (set.definition_type !== 'IfcElementQuantity') continue;
    for (const prop of set.properties) {
      if (pattern.test(prop.name)) return prop;
    }
  }
  return undefined;
}

export default function LocationSection({
  details,
  selectedEntityId,
  meshes,
  onSelect,
}: LocationSectionProps) {
  const lengthUnit = findUnit(details.project_units, 'LENGTHUNIT');
  const placement = details.placement;
  const spatialPath = details.spatial_path.length > 0
    ? details.spatial_path.filter((ref, index) => !(index === details.spatial_path.length - 1 && ref.id === selectedEntityId))
    : [];
  const pathToShow = spatialPath.length > 0 ? spatialPath : details.spatial_path;

  const locationRows: TableRow[] = [];
  if (placement) {
    locationRows.push({ name: 'Placement', value: `#${placement.placement_id}`, copyable: true });
    (['X', 'Y', 'Z'] as const).forEach((axis, index) => {
      const world = formatNumericWithUnit(placement.world_origin[index], lengthUnit);
      locationRows.push({
        name: `World ${axis}`,
        value: world.value,
        unit: world.unit,
        copyable: true,
      });
    });
    (['X', 'Y', 'Z'] as const).forEach((axis, index) => {
      const local = formatNumericWithUnit(placement.local_origin[index], lengthUnit);
      locationRows.push({
        name: `Local ${axis}`,
        value: local.value,
        unit: local.unit,
        copyable: true,
      });
    });
    locationRows.push({ name: 'Axis', value: formatCoords(placement.axis), copyable: true });
    locationRows.push({
      name: 'Ref direction',
      value: formatCoords(placement.ref_direction),
      copyable: true,
    });
  }

  const entityMeshes = selectedEntityId !== null ? meshes?.get(selectedEntityId) ?? [] : [];
  let bbox: { min: [number, number, number]; max: [number, number, number] } | null = null;
  let totalVertices = 0;
  let totalTriangles = 0;
  for (const mesh of entityMeshes) {
    totalVertices += Math.floor((mesh.vertices?.length ?? 0) / 3);
    totalTriangles += Math.floor((mesh.indices?.length ?? 0) / 3);
    if (mesh.bbox) {
      if (!bbox) {
        bbox = {
          min: [...mesh.bbox.min] as [number, number, number],
          max: [...mesh.bbox.max] as [number, number, number],
        };
      } else {
        for (let i = 0; i < 3; i += 1) {
          bbox.min[i] = Math.min(bbox.min[i], mesh.bbox.min[i]);
          bbox.max[i] = Math.max(bbox.max[i], mesh.bbox.max[i]);
        }
      }
    }
  }

  const geometryRows: TableRow[] = [];
  if (bbox) {
    const dims = [0, 1, 2].map((axis) =>
      convertMetersToUnit(Math.max(0, bbox!.max[axis] - bbox!.min[axis]), lengthUnit),
    );
    (['Length', 'Width', 'Height'] as const).forEach((label, index) => {
      const formatted = formatNumericWithUnit(dims[index], lengthUnit);
      geometryRows.push({ name: label, value: formatted.value, unit: formatted.unit, copyable: true });
    });
    const minCoords = bbox.min.map((v) => convertMetersToUnit(v, lengthUnit));
    const maxCoords = bbox.max.map((v) => convertMetersToUnit(v, lengthUnit));
    geometryRows.push({
      name: 'Bounding Box Min',
      value: minCoords.map((v) => new Intl.NumberFormat('en-US', { maximumFractionDigits: 3 }).format(v)).join(', '),
      unit: lengthUnit?.symbol ?? '',
      copyable: true,
    });
    geometryRows.push({
      name: 'Bounding Box Max',
      value: maxCoords.map((v) => new Intl.NumberFormat('en-US', { maximumFractionDigits: 3 }).format(v)).join(', '),
      unit: lengthUnit?.symbol ?? '',
      copyable: true,
    });
  }
  if (totalVertices > 0) geometryRows.push({ name: 'Vertices', value: totalVertices.toLocaleString() });
  if (totalTriangles > 0) geometryRows.push({ name: 'Triangles', value: totalTriangles.toLocaleString() });

  const area = findQuantity(details, /area/i);
  const volume = findQuantity(details, /volume/i);
  if (area) {
    const formatted = splitValue(area.value, area.numeric ?? null, area.unit ?? null);
    geometryRows.push({ name: `Area (${area.name})`, value: formatted.value, unit: formatted.unit, copyable: true });
  }
  if (volume) {
    const formatted = splitValue(volume.value, volume.numeric ?? null, volume.unit ?? null);
    geometryRows.push({ name: `Volume (${volume.name})`, value: formatted.value, unit: formatted.unit, copyable: true });
  }

  return (
    <div className="location-section">
      <div className="subsection">
        <h4 className="subsection-title">Spatial Path</h4>
        {pathToShow.length > 0 ? (
          <div className="entity-path">
            {pathToShow.map((ref, index) => (
              <span className="entity-path-item" key={`${ref.id}-${index}`}>
                {index > 0 && <span className="entity-path-sep">›</span>}
                <EntityLink entity={ref} onSelect={onSelect} />
              </span>
            ))}
          </div>
        ) : (
          <p className="section-note">None</p>
        )}
      </div>

      <div className="subsection">
        <h4 className="subsection-title">Location</h4>
        {placement ? <PropertyTable rows={locationRows} /> : <p className="section-note">No placement data</p>}
      </div>

      <div className="subsection">
        <h4 className="subsection-title">Geometry / Dimensions</h4>
        {geometryRows.length > 0 ? (
          <PropertyTable rows={geometryRows} />
        ) : (
          <p className="section-note">No geometry data</p>
        )}
      </div>
    </div>
  );
}
