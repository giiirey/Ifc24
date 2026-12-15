import type { PropertyData } from '../../hooks/useTauriIPC';
import { splitValue } from '../../utils/format';

export interface TableRow {
  name: string;
  value: string;
  unit?: string;
  copyable?: boolean;
  children?: TableRow[];
}

export function propertyRowsFrom(properties: PropertyData[]): TableRow[] {
  return properties.map((prop) => {
    const formatted = splitValue(prop.value, prop.numeric ?? null, prop.unit ?? null);
    return {
      name: prop.name || '—',
      value: formatted.value,
      unit: formatted.unit,
      copyable: true,
      children: prop.children && prop.children.length > 0 ? propertyRowsFrom(prop.children) : undefined,
    };
  });
}

function copyText(row: TableRow) {
  const text = row.unit ? `${row.value} ${row.unit}` : row.value;
  if (navigator.clipboard) {
    navigator.clipboard.writeText(text).catch(() => undefined);
  }
}

function TableRowView({ row, depth = 0 }: { row: TableRow; depth?: number }) {
  return (
    <>
      <div className="property-row property-row-grid">
        <span className="property-label" style={{ paddingLeft: depth * 12 }}>
          {row.name}
        </span>
        <span
          className={`property-value ${row.copyable ? 'copyable' : ''}`}
          title={row.copyable ? 'Click to copy' : row.value}
          onClick={() => row.copyable && copyText(row)}
        >
          {row.value}
        </span>
        <span className="property-unit">{row.unit || ''}</span>
      </div>
      {row.children?.map((child, index) => (
        <TableRowView key={`${child.name}-${index}`} row={child} depth={depth + 1} />
      ))}
    </>
  );
}

export default function PropertyTable({ rows }: { rows: TableRow[] }) {
  if (rows.length === 0) {
    return <p className="section-note">None</p>;
  }
  return (
    <div className="property-table">
      <div className="property-row property-row-grid property-row-header">
        <span>Name</span>
        <span>Value</span>
        <span>Unit</span>
      </div>
      {rows.map((row, index) => (
        <TableRowView key={`${row.name}-${index}`} row={row} />
      ))}
    </div>
  );
}
