import type { ClassificationInfo } from '../../hooks/useTauriIPC';
import EntityLink from './EntityLink';
import PropertyTable, { type TableRow } from './PropertyTable';

interface ClassificationSectionProps {
  classifications: ClassificationInfo[];
  onSelect: (id: number) => void;
}

function dash(value?: string | null): string {
  return value && value.length > 0 ? value : '—';
}

export default function ClassificationSection({ classifications, onSelect }: ClassificationSectionProps) {
  if (classifications.length === 0) {
    return <p className="section-note">None</p>;
  }
  return (
    <div className="classification-list">
      {classifications.map((classification, index) => {
        const rows: TableRow[] = [
          { name: 'Classification', value: dash(classification.classification), copyable: true },
          { name: 'Reference', value: dash(classification.identification), copyable: true },
          { name: 'Name', value: dash(classification.name), copyable: true },
          { name: 'Source', value: dash(classification.source), copyable: true },
          { name: 'Edition', value: dash(classification.edition), copyable: true },
          { name: 'Edition date', value: dash(classification.edition_date), copyable: true },
          { name: 'Location', value: dash(classification.location), copyable: true },
          { name: 'Description', value: dash(classification.description), copyable: true },
        ];
        const refLabel = classification.name || classification.identification || `#${classification.id}`;
        return (
          <div className="classification-card" key={`${classification.id}-${index}`}>
            <div className="classification-header">
              <EntityLink
                entity={{
                  id: classification.id,
                  ifc_type: 'IfcClassificationReference',
                  name: classification.classification || refLabel,
                }}
                onSelect={onSelect}
              />
            </div>
            <PropertyTable rows={rows} />
          </div>
        );
      })}
    </div>
  );
}
