interface TopToolbarProps {
  onOpenFile: () => void;
  onUpdateView: () => void;
}

// Top toolbar spanning the whole window. Plain flex container so new buttons
// can be appended here in the future.
function TopToolbar({ onOpenFile, onUpdateView }: TopToolbarProps) {
  return (
    <div className="top-toolbar">
      <div className="toolbar-actions">
        <button type="button" className="toolbar-button" onClick={onOpenFile}>
          Open IFC File
        </button>
        <button
          type="button"
          className="toolbar-button"
          onClick={onUpdateView}
          title="Clear the selection and restore the original transparency"
        >
          Update view
        </button>
      </div>
    </div>
  );
}

export default TopToolbar;