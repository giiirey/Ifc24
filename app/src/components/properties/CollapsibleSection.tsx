import { useState, type ReactNode } from 'react';

interface CollapsibleSectionProps {
  title: string;
  subtitle?: string;
  count?: number;
  children: ReactNode;
  defaultOpen?: boolean;
  nested?: boolean;
}

export default function CollapsibleSection({
  title,
  subtitle,
  count,
  children,
  defaultOpen = true,
  nested = false,
}: CollapsibleSectionProps) {
  const [isOpen, setIsOpen] = useState(defaultOpen);

  return (
    <div className={nested ? 'collapsible-group' : 'properties-section'}>
      <button
        type="button"
        className={nested ? 'collapsible-group-header' : 'section-header section-header-button'}
        onClick={() => setIsOpen((open) => !open)}
      >
        <span className="section-toggle">{isOpen ? '▼' : '▶'}</span>
        <span className="section-title">{title}</span>
        {subtitle && <span className="section-subtitle">{subtitle}</span>}
        {count !== undefined && <span className="section-count">{count}</span>}
      </button>
      {isOpen && (
        <div className={nested ? 'collapsible-group-content' : 'section-content'}>{children}</div>
      )}
    </div>
  );
}
