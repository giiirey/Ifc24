import type { EntityDetails } from '../../hooks/useTauriIPC';
import type { MeshItem } from '../../store/modelStore';
import PropertyTable, { type TableRow } from './PropertyTable';
import { splitValue } from '../../utils/format';

interface MaterialsSectionProps {
  details: EntityDetails;
  selectedEntityId: number | null;
  meshes?: Map<number, MeshItem[]>;
}

function colorToHex(color?: [number, number, number]): string | null {
  if (!color) return null;
  const channel = (value: number) => {
    const clamped = Math.max(0, Math.min(1, value));
    return Math.round(clamped * 255).toString(16).padStart(2, '0');
  };
  return `#${channel(color[0])}${channel(color[1])}${channel(color[2])}`;
}

export default function MaterialsSection({ details, selectedEntityId, meshes }: MaterialsSectionProps) {
  const entityMeshes = selectedEntityId !== null ? meshes?.get(selectedEntityId) ?? [] : [];
  const meshMaterial = entityMeshes.find((mesh) => mesh.material)?.material;
  const colorDiffuse = meshMaterial?.color_diffuse as [number, number, number] | undefined;
  const colorHex = colorToHex(colorDiffuse);

  const appearanceRows: TableRow[] = [];
  if (meshMaterial) {
    appearanceRows.push({ name: 'Material name', value: meshMaterial.name || '—', copyable: true });
    if (colorHex) {
      appearanceRows.push({ name: 'Diffuse color', value: colorHex, copyable: true });
    }
    if (meshMaterial.opacity !== undefined) {
      appearanceRows.push({ name: 'Opacity', value: String(meshMaterial.opacity) });
    }
    if (meshMaterial.roughness !== undefined) {
      appearanceRows.push({ name: 'Roughness', value: String(meshMaterial.roughness) });
    }
    if (meshMaterial.metalness !== undefined) {
      appearanceRows.push({ name: 'Metalness', value: String(meshMaterial.metalness) });
    }
  }

  if (details.materials.length === 0 && appearanceRows.length === 0) {
    return <p className="section-note">None</p>;
  }

  return (
    <div className="materials-section">
      {details.materials.map((material, index) => {
        const rows: TableRow[] = [];
        if (material.category) rows.push({ name: 'Category', value: material.category, copyable: true });
        if (material.description) rows.push({ name: 'Description', value: material.description, copyable: true });
        material.profiles.forEach((profile, profileIndex) => {
          rows.push({ name: `Profile ${profileIndex + 1}`, value: profile, copyable: true });
        });
        material.constituents.forEach((constituent, constituentIndex) => {
          rows.push({ name: `Constituent ${constituentIndex + 1}`, value: constituent, copyable: true });
        });
        material.layers.forEach((layer, layerIndex) => {
          const thickness = layer.thickness
            ? splitValue(layer.thickness.raw, layer.thickness.numeric ?? null, layer.thickness.unit ?? null, true)
            : null;
          const children: TableRow[] = [];
          if (layer.category) children.push({ name: 'Category', value: layer.category, copyable: true });
          if (layer.is_ventilated !== null && layer.is_ventilated !== undefined) {
            children.push({ name: 'Ventilated', value: layer.is_ventilated ? 'Yes' : 'No' });
          }
          rows.push({
            name: layer.name || `Layer ${layerIndex + 1}`,
            value: thickness?.value ?? '—',
            unit: thickness?.unit ?? '',
            copyable: true,
            children: children.length > 0 ? children : undefined,
          });
        });

        return (
          <div className="material-card" key={`${material.name}-${index}`}>
            <div className="material-header">
              <span className="material-name">{material.name || 'Material'}</span>
              <span className="pset-type">{material.kind}</span>
            </div>
            {material.layers.length > 0 && (
              <div className="material-layers-heading">Layers</div>
            )}
            {rows.length > 0 ? <PropertyTable rows={rows} /> : null}
          </div>
        );
      })}

      {appearanceRows.length > 0 && (
        <div className="material-card appearance-card">
          <div className="material-header">
            <span className="material-name">Appearance</span>
            {colorHex && (
              <span
                className="color-swatch"
                style={{ width: '18px', height: '12px', background: colorHex }}
                title={colorHex}
              />
            )}
          </div>
          <PropertyTable rows={appearanceRows} />
        </div>
      )}
    </div>
  );
}
