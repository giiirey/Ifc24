import type { RelationGroup } from '../../hooks/useTauriIPC';
import EntityLink from './EntityLink';

interface RelationsSectionProps {
  relations: RelationGroup[];
  onSelect: (id: number) => void;
}

export default function RelationsSection({ relations, onSelect }: RelationsSectionProps) {
  if (relations.length === 0) {
    return <p className="section-note">None</p>;
  }
  return (
    <div className="relations-list">
      {relations.map((group, index) => (
        <div className="relation-group" key={`${group.kind}-${group.label}-${index}`}>
          <div className="relation-group-header">
            <span className="pset-name">{group.label || group.kind}</span>
            {group.kind && group.kind !== group.label && (
              <span className="pset-type">{group.kind}</span>
            )}
            <span className="section-count">{group.entities.length}</span>
          </div>
          <div className="relation-entities">
            {group.entities.map((entity) => (
              <EntityLink key={`${group.kind}-${entity.id}`} entity={entity} onSelect={onSelect} />
            ))}
          </div>
        </div>
      ))}
    </div>
  );
}
