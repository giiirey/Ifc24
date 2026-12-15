import type { UnitInfo } from '../hooks/useTauriIPC';

const numberFormatter = new Intl.NumberFormat('en-US', {
  maximumFractionDigits: 4,
  useGrouping: true,
});

export function formatNumber(value: number): string {
  if (!Number.isFinite(value)) return String(value);
  return numberFormatter.format(value);
}

export function parseNumeric(raw: string): number | null {
  const trimmed = raw.trim().replace(/\.$/, '');
  if (!trimmed) return null;
  if (!/^[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?$/.test(trimmed)) return null;
  const parsed = Number(trimmed);
  return Number.isFinite(parsed) ? parsed : null;
}

export interface FormattedValue {
  value: string;
  unit: string;
}

export function splitValue(
  raw: string,
  numeric?: number | null,
  unit?: UnitInfo | null,
  treatAsNumeric = false,
): FormattedValue {
  const num = numeric ?? (treatAsNumeric || unit ? parseNumeric(raw) : null);
  const unitSymbol = unit?.symbol ?? '';
  if (num !== null && Number.isFinite(num)) {
    return { value: formatNumber(num), unit: unitSymbol };
  }
  return { value: raw || '—', unit: unitSymbol };
}

export function formatNumericWithUnit(value: number, unit?: UnitInfo | null): FormattedValue {
  return {
    value: formatNumber(value),
    unit: unit?.symbol ?? '',
  };
}

export function convertMetersToUnit(meters: number, unit?: UnitInfo | null): number {
  if (!unit || !Number.isFinite(unit.si_factor) || unit.si_factor === 0) return meters;
  return meters / unit.si_factor;
}

export function findUnit(units: UnitInfo[] | undefined, unitType: string): UnitInfo | undefined {
  if (!units) return undefined;
  const wanted = unitType.toUpperCase();
  return units.find((u) => (u.unit_type || '').toUpperCase() === wanted);
}

export function formatCoords(values: [number, number, number]): string {
  return values.map((v) => formatNumber(v)).join(', ');
}
