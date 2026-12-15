import type { EntityRef } from '../../hooks/useTauriIPC';

interface EntityLinkProps {
  entity: EntityRef;
  onSelect?: (id: number) => void;
  showType?: boolean;
}

export default function EntityLink({ entity, onSelect, showType = true }: EntityLinkProps) {
  const label = entity.name || `#${entity.id}`;
  return (
    <button
      type="button"
      className="entity-link"
      title={`#${entity.id} ${entity.ifc_type}`}
      onClick={() => onSelect?.(entity.id)}
    >
      {showType && <span className="entity-link-type">{entity.ifc_type}</span>}
      <span className="entity-link-name">{label}</span>
    </button>
  );
}
