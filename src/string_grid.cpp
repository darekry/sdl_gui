#include "string_grid.hpp"
#include "gui_manager.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include "constants.hpp"
#include "context_menu.hpp"
#include "render_helpers.hpp"

#include "std.hpp"

StringGrid::StringGrid(GUIManager& manager, int x, int y, int width, int height,
                       size_t initialRows, size_t initialCols)
    : Panel(manager, x, y, width, height) {
    
    setColumnCount(initialCols);
    setRowCount(initialRows);
    setupSliders();
    setClipChildren(true);
}

// Data management
void StringGrid::setRowCount(size_t rows) {
    const size_t oldCount = m_rows.size();
    m_rows.resize(rows);
    for (size_t r = oldCount; r < rows; ++r) {
        RowRecord& row = m_rows[r];
        row.cells.resize(m_columnWidths.size());
        row.cellMetadata.resize(m_columnWidths.size());
        row.textures.resize(m_columnWidths.size());
    }
    clampSelectionToBounds();
    updateSliderRanges();
}

void StringGrid::setColumnCount(size_t cols) {
    m_columnWidths.resize(cols, 100);
    m_columnHeaders.resize(cols);
    m_columnHeaderTextures.resize(cols);
    for (size_t i = 0; i < cols; ++i) {
        if (m_columnHeaders[i].empty()) {
            m_columnHeaders[i] = std::to_string(i + 1);
        }
    }
    for (RowRecord& row : m_rows) {
        row.cells.resize(cols);
        row.cellMetadata.resize(cols);
        row.textures.resize(cols);
    }
    clampSelectionToBounds();
    updateSliderRanges();
}

size_t StringGrid::getRowCount() const {
    return m_rows.size();
}

size_t StringGrid::getColumnCount() const {
    return m_columnWidths.size();
}

void StringGrid::setCellText(size_t row, size_t col, std::string_view text) {
    if (row < m_rows.size() && col < m_rows[row].cells.size()) {
        m_rows[row].cells[col] = text;
        resetCellTextTexture(row, col);
        markDirty();
    }
}

std::string_view StringGrid::getCellText(size_t row, size_t col) const {
    if (row < m_rows.size() && col < m_rows[row].cells.size()) {
        return m_rows[row].cells[col];
    }
    return "";
}

void StringGrid::clear() {
    m_rows.clear();
    clearSelection();
    resetTextTextures();
    updateSliderRanges();
    markDirty();
}

// Batch row/cell APIs and metadata
void StringGrid::resetCellTextTexture(size_t row, size_t col) {
    if (row < m_rows.size() && col < m_rows[row].textures.size()) {
        m_rows[row].textures[col].reset();
    }
}

void StringGrid::resetRowCellTextures(size_t row) {
    if (row < m_rows.size()) {
        for (auto& lease : m_rows[row].textures) {
            lease.reset();
        }
    }
}

std::string_view StringGrid::rowIdAt(size_t row) const {
    if (row < m_rows.size()) {
        return m_rows[row].metadata.id;
    }
    return {};
}

CellMetadata* StringGrid::cellMetadataAt(size_t row, size_t col) {
    if (row < m_rows.size() && col < m_rows[row].cellMetadata.size()) {
        return &m_rows[row].cellMetadata[col];
    }
    return nullptr;
}

const CellMetadata* StringGrid::cellMetadataAt(size_t row, size_t col) const {
    if (row < m_rows.size() && col < m_rows[row].cellMetadata.size()) {
        return &m_rows[row].cellMetadata[col];
    }
    return nullptr;
}

bool StringGrid::isCellEnabled(size_t row, size_t col) const {
    return row < m_rows.size() && col < m_rows[row].cells.size() && isRowEnabled(row);
}

void StringGrid::setRows(std::vector<GridRow> rows) {
    size_t cols = m_columnWidths.size();
    for (const auto& row : rows) {
        cols = std::max(cols, row.cells.size());
    }
    setColumnCount(cols);
    resetTextTextures();
    m_rows.clear();
    m_rows.resize(rows.size());
    for (size_t r = 0; r < rows.size(); ++r) {
        RowRecord& record = m_rows[r];
        record.cells.assign(cols, {});
        const size_t copyCount = std::min(cols, rows[r].cells.size());
        for (size_t c = 0; c < copyCount; ++c) {
            record.cells[c] = rows[r].cells[c];
        }
        record.metadata = rows[r].metadata;
        record.metadata.selected = false;
        record.metadata.current = false;
        record.cellMetadata.resize(cols);
        record.textures.resize(cols);
    }
    clearSelection();
    updateSliderRanges();
    markDirty();
}

void StringGrid::setRow(size_t row, const std::vector<std::string>& cells, const RowMetadata& metadata) {
    if (row >= m_rows.size()) {
        return;
    }
    if (cells.size() > m_columnWidths.size()) {
        setColumnCount(cells.size());
    }
    RowRecord& record = m_rows[row];
    const size_t cols = m_columnWidths.size();
    record.cells.assign(cols, {});
    const size_t copyCount = std::min(cols, cells.size());
    for (size_t c = 0; c < copyCount; ++c) {
        record.cells[c] = cells[c];
    }
    record.textures.clear();
    record.textures.resize(cols);
    setRowMetadata(row, metadata);
    markDirty();
}

void StringGrid::insertRow(size_t row, const std::vector<std::string>& cells, const RowMetadata& metadata) {
    const size_t count = m_rows.size();
    row = std::min(row, count);
    if (cells.size() > m_columnWidths.size()) {
        setColumnCount(cells.size());
    }
    RowRecord record;
    const size_t cols = m_columnWidths.size();
    record.cells.assign(cols, {});
    const size_t copyCount = std::min(cols, cells.size());
    for (size_t c = 0; c < copyCount; ++c) {
        record.cells[c] = cells[c];
    }
    record.metadata = metadata;
    record.metadata.selected = false;
    record.metadata.current = false;
    record.cellMetadata.resize(cols);
    record.textures.resize(cols);
    m_rows.insert(m_rows.begin() + static_cast<std::ptrdiff_t>(row), std::move(record));
    updateSliderRanges();
    markDirty();
}

void StringGrid::removeRow(size_t row) {
    if (row >= m_rows.size()) {
        return;
    }
    auto selected = m_selectedCell;
    auto selStart = m_selectionStart;
    auto selEnd = m_selectionEnd;

    m_rows.erase(m_rows.begin() + static_cast<std::ptrdiff_t>(row));

    bool selectionChanged = false;
    if (selected && selected->row == row) {
        clearSelection();
        selectionChanged = true;
    } else if (selected && selected->row > row) {
        m_selectedCell = CellCoord{selected->row - 1, selected->col};
        selectionChanged = true;
    }
    if (selStart && selStart->row > row) {
        selStart->row -= 1;
        selectionChanged = true;
    }
    if (selEnd && selEnd->row > row) {
        selEnd->row -= 1;
        selectionChanged = true;
    }
    if (selectionChanged && m_selectedCell) {
        m_selectionStart = selStart;
        m_selectionEnd = selEnd;
        const SelectionRange range{m_selectionStart.value_or(*m_selectedCell),
                                   m_selectionEnd.value_or(*m_selectedCell)};
        emitSelectionChanged(range, std::string(rowIdAt(m_selectedCell->row)));
    }
    updateSliderRanges();
    markDirty();
}

void StringGrid::setRowMetadata(size_t row, const RowMetadata& metadata) {
    if (row >= m_rows.size()) {
        return;
    }
    RowMetadata updated = metadata;
    if (updated.id.empty()) {
        updated.id = m_rows[row].metadata.id;
    }
    updated.selected = false;
    updated.current = false;
    const bool enabledChanged = updated.enabled != m_rows[row].metadata.enabled;
    m_rows[row].metadata = std::move(updated);
    resetRowCellTextures(row);
    if (enabledChanged && !m_rows[row].metadata.enabled && rowInSelection(row)) {
        clearSelection();
    }
    markDirty();
}

RowMetadata StringGrid::getRowMetadata(size_t row) const {
    if (row >= m_rows.size()) {
        return {};
    }
    RowMetadata metadata = m_rows[row].metadata;
    metadata.selected = rowInSelection(row);
    metadata.current = m_selectedCell && m_selectedCell->row == row;
    return metadata;
}

void StringGrid::setRowId(size_t row, std::string id) {
    if (row < m_rows.size()) {
        m_rows[row].metadata.id = std::move(id);
    }
}

std::string_view StringGrid::getRowId(size_t row) const {
    return rowIdAt(row);
}

void StringGrid::setRowEnabled(size_t row, bool enabled) {
    if (row >= m_rows.size() || m_rows[row].metadata.enabled == enabled) {
        return;
    }
    RowMetadata metadata = m_rows[row].metadata;
    metadata.enabled = enabled;
    setRowMetadata(row, metadata);
}

bool StringGrid::isRowEnabled(size_t row) const {
    return row < m_rows.size() && m_rows[row].metadata.enabled;
}

void StringGrid::clampSelectionToBounds() {
    const size_t rows = m_rows.size();
    const size_t cols = m_columnWidths.size();
    if (rows == 0 || cols == 0) {
        m_selectedCell.reset();
        m_selectionStart.reset();
        m_selectionEnd.reset();
        m_isSelecting = false;
        return;
    }
    auto clampCoord = [rows, cols](CellCoord coord) {
        coord.row = std::min(coord.row, rows - 1);
        coord.col = std::min(coord.col, cols - 1);
        return coord;
    };
    if (m_selectedCell) {
        m_selectedCell = clampCoord(*m_selectedCell);
    }
    if (m_selectionStart) {
        m_selectionStart = clampCoord(*m_selectionStart);
    }
    if (m_selectionEnd) {
        m_selectionEnd = clampCoord(*m_selectionEnd);
    }
}

bool StringGrid::rowInSelection(size_t row) const {
    if (const auto range = getSelectionRange()) {
        const SelectionRange normalized = range->normalized();
        return row >= normalized.start.row && row <= normalized.end.row;
    }
    return false;
}

void StringGrid::emitSelectionChanged(const SelectionRange& range, const std::string& rowId) {
    if (m_onSelectionChange) {
        m_onSelectionChange(this, range);
    }
    if (m_onSelectionChangeWithId) {
        m_onSelectionChangeWithId(this, range, rowId);
    }
    onSelectionDidChange(range, rowId);
}

void StringGrid::setRowSelected(size_t row, bool selected) {
    if (row >= m_rows.size()) {
        return;
    }
    if (selected) {
        if (isRowEnabled(row) && !m_columnWidths.empty()) {
            setSelectedCell(row, 0);
        }
        return;
    }
    if (m_selectedCell && m_selectedCell->row == row) {
        clearSelection();
    } else {
        markDirty();
    }
}

bool StringGrid::isRowSelected(size_t row) const {
    return row < m_rows.size() && rowInSelection(row);
}

void StringGrid::setCurrentRow(size_t row) {
    setRowSelected(row, true);
}

bool StringGrid::isRowCurrent(size_t row) const {
    return row < m_rows.size() && m_selectedCell && m_selectedCell->row == row;
}

void StringGrid::setRowBackgroundColor(size_t row, std::optional<SDL_Color> color) {
    if (row < m_rows.size()) {
        m_rows[row].metadata.backgroundColor = color;
        markDirty();
    }
}

void StringGrid::setRowTextColor(size_t row, std::optional<SDL_Color> color) {
    if (row < m_rows.size()) {
        m_rows[row].metadata.textColor = color;
        resetRowCellTextures(row);
        markDirty();
    }
}

void StringGrid::setRowIcon(size_t row, std::optional<std::string> icon) {
    if (row < m_rows.size()) {
        m_rows[row].metadata.icon = std::move(icon);
        markDirty();
    }
}

void StringGrid::setCellMetadata(size_t row, size_t col, const CellMetadata& metadata) {
    if (row >= m_rows.size() || col >= m_rows[row].cells.size()) {
        return;
    }
    if (col >= m_rows[row].cellMetadata.size()) {
        m_rows[row].cellMetadata.resize(m_columnWidths.size());
    }
    m_rows[row].cellMetadata[col] = metadata;
    resetCellTextTexture(row, col);
    markDirty();
}

CellMetadata StringGrid::getCellMetadata(size_t row, size_t col) const {
    if (const auto* meta = cellMetadataAt(row, col)) {
        return *meta;
    }
    return {};
}

void StringGrid::setCellBackgroundColor(size_t row, size_t col, std::optional<SDL_Color> color) {
    if (auto* meta = cellMetadataAt(row, col)) {
        meta->backgroundColor = color;
        markDirty();
    }
}

void StringGrid::setCellTextColor(size_t row, size_t col, std::optional<SDL_Color> color) {
    if (auto* meta = cellMetadataAt(row, col)) {
        meta->textColor = color;
        resetCellTextTexture(row, col);
        markDirty();
    }
}

void StringGrid::setCellIcon(size_t row, size_t col, std::optional<std::string> icon) {
    if (auto* meta = cellMetadataAt(row, col)) {
        meta->icon = std::move(icon);
        markDirty();
    }
}

void StringGrid::resetTextTextures() {
    for (RowRecord& row : m_rows) {
        for (auto& lease : row.textures) {
            lease.reset();
        }
        row.headerTexture.reset();
    }
    m_columnHeaderTextures.clear();
    m_columnHeaderTextures.resize(m_columnWidths.size());
    m_textTextureFont = nullptr;
    m_cellTextTextureColor = SDL_Color{0, 0, 0, 0};
    m_headerTextTextureColor = SDL_Color{0, 0, 0, 0};
}

void StringGrid::ensureTextTextureStyle(const SharedFont& font, SDL_Color cellColor, SDL_Color headerColor) {
    auto same = [](const SDL_Color& a, const SDL_Color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    };
    TTF_Font* fontPtr = font.get();
    if (fontPtr == m_textTextureFont && same(cellColor, m_cellTextTextureColor) &&
        same(headerColor, m_headerTextTextureColor)) {
        return;
    }
    // Font/color changed (theme switch, setStyle): every cached lease belongs
    // to the old parameters. Rebuilt lazily on the next draw.
    resetTextTextures();
    m_textTextureFont = fontPtr;
    m_cellTextTextureColor = cellColor;
    m_headerTextTextureColor = headerColor;
}

TextureManager::TextLease& StringGrid::cellLease(size_t row, size_t col) {
    RowRecord& record = m_rows[row];
    if (record.textures.size() < record.cells.size()) {
        record.textures.resize(record.cells.size());
    }
    return record.textures[col];
}

void StringGrid::sortByColumn(size_t col, SortDirection dir) {
    if (col >= m_columnWidths.size()) {
        return;
    }
    
    m_sortColumn = col;
    m_sortDirection = dir;
    // Sort arrows are part of header text and cells move between rows:
    // drop all text leases so the next draw re-acquires correct textures.
    for (RowRecord& row : m_rows) {
        for (auto& lease : row.textures) {
            lease.reset();
        }
        row.headerTexture.reset();
    }
    m_columnHeaderTextures.clear();

    if (dir == SortDirection::None) {
        return;
    }
    
    // Check if a custom comparator exists for this column
    bool hasCustom = m_customComparators.find(col) != m_customComparators.end();
    
    // Sort row records atomically: text, row metadata, cell metadata and
    // texture leases move together.
    std::vector<size_t> order(m_rows.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::stable_sort(order.begin(), order.end(),
        [col, dir, hasCustom, this](size_t indexA, size_t indexB) {
            const auto& rowA = m_rows[indexA].cells;
            const auto& rowB = m_rows[indexB].cells;
            // Handle rows with different sizes - maintain consistent ordering
            // Rows with fewer columns come first (or last depending on direction)
            const size_t sizeA = rowA.size();
            const size_t sizeB = rowB.size();
            
            if (col >= sizeA && col >= sizeB) {
                // Both rows don't have this column - compare by row size
                return (dir == SortDirection::Ascending) ? (sizeA < sizeB) : (sizeA > sizeB);
            }
            if (col >= sizeA) {
                // rowA doesn't have this column - it comes first (ascending) or last (descending)
                return dir == SortDirection::Ascending;
            }
            if (col >= sizeB) {
                // rowB doesn't have this column - rowA comes last (ascending) or first (descending)
                return dir == SortDirection::Descending;
            }
            
            const auto& cellA = rowA[col];
            const auto& cellB = rowB[col];
            
            // Use the custom comparator if present
            if (hasCustom) {
                const auto& comparator = m_customComparators.at(col);
                if (dir == SortDirection::Ascending) {
                    return comparator(cellA, cellB);
                } else {
                    return comparator(cellB, cellA);  // Reverse order for descending
                }
            }
            
            // Default logic: try comparing as numbers
            try {
                double numA = std::stod(cellA);
                double numB = std::stod(cellB);
                if (dir == SortDirection::Ascending) {
                    return numA < numB;
                } else {
                    return numA > numB;
                }
            } catch (...) {
                // If they are not numbers, compare as text
                if (dir == SortDirection::Ascending) {
                    return cellA < cellB;
                } else {
                    return cellA > cellB;
                }
            }
        });

    std::vector<RowRecord> sorted;
    sorted.reserve(order.size());
    for (size_t index : order) {
        if (index < m_rows.size()) {
            sorted.push_back(std::move(m_rows[index]));
        } else {
            sorted.emplace_back();
        }
    }
    m_rows = std::move(sorted);
    markDirty();
}

// Custom comparator management
void StringGrid::setCustomComparator(size_t col, CompareFunc func) {
    m_customComparators[col] = std::move(func);
}

void StringGrid::clearCustomComparator(size_t col) {
    m_customComparators.erase(col);
}

void StringGrid::clearAllCustomComparators() {
    m_customComparators.clear();
}

bool StringGrid::hasCustomComparator(size_t col) const {
    return m_customComparators.find(col) != m_customComparators.end();
}

// Column geometry
void StringGrid::setColumnWidth(size_t col, int width) {
    if (col < m_columnWidths.size()) {
        m_columnWidths[col] = std::max(20, width);
        updateSliderRanges();
    }
}

void StringGrid::setRowHeight(int height) {
    m_rowHeight = std::max(16, height);
    updateSliderRanges();
}

void StringGrid::setHeaderHeight(int height) {
    m_headerHeight = std::max(16, height);
}

void StringGrid::setRowHeaderWidth(int width) {
    m_rowHeaderWidth = std::max(20, width);
}

// Headers
void StringGrid::setColumnHeader(size_t col, std::string_view text) {
    if (col < m_columnHeaders.size()) {
        m_columnHeaders[col] = text;
        if (col < m_columnHeaderTextures.size()) {
            m_columnHeaderTextures[col].reset();
        }
    }
}

void StringGrid::setShowRowHeaders(bool show) {
    m_showRowHeaders = show;
}

void StringGrid::setShowColumnHeaders(bool show) {
    m_showColumnHeaders = show;
}

// Selection
void StringGrid::setSelectedCell(size_t row, size_t col) {
    if (row < m_rows.size() && col < m_columnWidths.size() && isRowEnabled(row)) {
        m_selectedCell = {row, col};
        m_selectionStart = {row, col};
        m_selectionEnd = {row, col};
        ensureCellVisible(row, col);
        const SelectionRange range{m_selectedCell.value(), m_selectedCell.value()};
        emitSelectionChanged(range, std::string(rowIdAt(row)));
        markDirty();
    }
}

void StringGrid::setSelectionRange(size_t startRow, size_t startCol, size_t endRow, size_t endCol) {
    if (startRow < m_rows.size() && startCol < m_columnWidths.size() &&
        endRow < m_rows.size() && endCol < m_columnWidths.size() &&
        isRowEnabled(startRow) && isRowEnabled(endRow)) {
        m_selectionStart = {startRow, startCol};
        m_selectionEnd = {endRow, endCol};
        m_selectedCell = {startRow, startCol};
        const SelectionRange range{m_selectionStart.value(), m_selectionEnd.value()};
        emitSelectionChanged(range, std::string(rowIdAt(startRow)));
        markDirty();
    }
}

void StringGrid::clearSelection() {
    m_selectedCell = std::nullopt;
    m_selectionStart = std::nullopt;
    m_selectionEnd = std::nullopt;
    m_isSelecting = false;
    onSelectionDidChange(std::nullopt, {});
    markDirty();
}

void StringGrid::onSelectionDidChange(const std::optional<SelectionRange>&, const std::string&) {
}

std::optional<CellCoord> StringGrid::getSelectedCell() const {
    return m_selectedCell;
}

std::optional<SelectionRange> StringGrid::getSelectionRange() const {
    if (m_selectionStart && m_selectionEnd) {
        return SelectionRange{m_selectionStart.value(), m_selectionEnd.value()};
    }
    return std::nullopt;
}

// Editing
void StringGrid::setEditable(bool editable) {
    m_editable = editable;
    if (!m_editable && m_isEditing) {
        stopEditing();
    }
}

bool StringGrid::isEditable() const {
    return m_editable;
}

void StringGrid::startEditing(size_t row, size_t col) {
    if (!m_editable || row >= m_rows.size() || col >= m_columnWidths.size()) {
        return;
    }
    
    stopEditing();
    
    m_editingCell = {row, col};
    m_isEditing = true;
    // Dynamiczny flip isOverlay(): odśwież widok OverlayStacka.
    m_manager.notifyOverlayChanged();
    
    SDL_Rect cellRect = getCellRect(row, col);
    m_cellEditor = std::make_unique<TextInput>(m_manager, cellRect.x, cellRect.y, 
                                                 cellRect.w, cellRect.h);
    m_cellEditor->setText(getCellText(row, col));
    m_cellEditor->setOnEnterPressed([this](TextInput*) {
        stopEditing();
    });
    
    m_manager.setKeyboardFocus(m_cellEditor.get());
}

void StringGrid::stopEditing() {
    if (m_cellEditor) {
        if (m_editingCell.isValid()) {
            std::string newText = m_cellEditor->getText();
            if (m_editingCell.row < m_rows.size() && m_editingCell.col < m_rows[m_editingCell.row].cells.size()) {
                m_rows[m_editingCell.row].cells[m_editingCell.col] = newText;
                resetCellTextTexture(m_editingCell.row, m_editingCell.col);
                if (m_onCellEdit) {
                    m_onCellEdit(this, m_editingCell, newText);
                }
                if (m_onCellEditWithId) {
                    m_onCellEditWithId(this, m_editingCell, newText,
                                       std::string(rowIdAt(m_editingCell.row)));
                }
            }
        }

        if (m_manager.getKeyboardFocus() == m_cellEditor.get()) {
            m_manager.setKeyboardFocus(nullptr);
        }
    }

    m_isEditing = false;
    m_editingCell = CellCoord::invalid();
    m_cellEditor.reset();
    // Koniec dynamicznego isOverlay(): odśwież widok OverlayStacka.
    m_manager.notifyOverlayChanged();
}

bool StringGrid::isEditing() const {
    return m_isEditing;
}

// Slider control
void StringGrid::setHorizontalScrollEnabled(bool enabled) {
    m_hScrollEnabled = enabled;
    if (m_hSlider) {
        m_hSlider->setVisible(enabled);
    }
    if (!enabled) {
        m_hScrollOffset = 0;
    }
    updateSliderRanges();
}

void StringGrid::setVerticalScrollEnabled(bool enabled) {
    m_vScrollEnabled = enabled;
    if (m_vSlider) {
        m_vSlider->setVisible(enabled);
    }
    if (!enabled) {
        m_vScrollOffset = 0;
    }
    updateSliderRanges();
}

bool StringGrid::isHorizontalScrollEnabled() const {
    return m_hScrollEnabled;
}

bool StringGrid::isVerticalScrollEnabled() const {
    return m_vScrollEnabled;
}

// Setters for special colors
void StringGrid::setSelectionColor(SDL_Color color) {
    m_selectionColor = color;
}

void StringGrid::setSelectedCellBorderColor(SDL_Color color) {
    m_selectedCellBorderColor = color;
}

// Getters for special colors
SDL_Color StringGrid::getSelectionColor() const {
    return m_selectionColor;
}

SDL_Color StringGrid::getSelectedCellBorderColor() const {
    return m_selectedCellBorderColor;
}

// Callbacks
void StringGrid::setOnCellClick(CellCallback callback) {
    m_onCellClick = std::move(callback);
}

void StringGrid::setOnCellDoubleClick(CellCallback callback) {
    m_onCellDoubleClick = std::move(callback);
}

void StringGrid::setOnCellEdit(EditCallback callback) {
    m_onCellEdit = std::move(callback);
}

void StringGrid::setOnSelectionChange(SelectionCallback callback) {
    m_onSelectionChange = std::move(callback);
}

void StringGrid::setOnCellClickWithId(CellIdCallback callback) {
    m_onCellClickWithId = std::move(callback);
}

void StringGrid::setOnCellDoubleClickWithId(CellIdCallback callback) {
    m_onCellDoubleClickWithId = std::move(callback);
}

void StringGrid::setOnCellEditWithId(EditIdCallback callback) {
    m_onCellEditWithId = std::move(callback);
}

void StringGrid::setOnSelectionChangeWithId(SelectionIdCallback callback) {
    m_onSelectionChangeWithId = std::move(callback);
}

void StringGrid::setOnCellActivate(CellCallback callback) {
    m_onCellActivate = std::move(callback);
}

void StringGrid::setOnCellActivateWithId(CellIdCallback callback) {
    m_onCellActivateWithId = std::move(callback);
}

void StringGrid::setCellDrawHook(CellDrawHook hook) {
    m_cellDrawHook = std::move(hook);
    markDirty();
}

void StringGrid::clearCellDrawHook() {
    m_cellDrawHook = nullptr;
    markDirty();
}

bool StringGrid::hasCellDrawHook() const {
    return static_cast<bool>(m_cellDrawHook);
}

// GUIElement overrides
ComponentType StringGrid::getComponentTypeId() const {
    return ComponentType::StringGrid;
}

void StringGrid::onMouseCaptureLost() {
    m_isSelecting = false;
}

bool StringGrid::isOverlay() const {
    return m_isEditing;
}

void StringGrid::renderOverlay(SDL_Renderer* renderer) {
    if (m_isEditing && m_cellEditor) {
        m_cellEditor->render(renderer);
    }
}

// Event handler helpers
bool StringGrid::handleMouseButtonDown(const SDL_Event& e) {
    auto absPos = getAbsolutePosition();
    int localX = static_cast<int>(e.button.x) - absPos.x;
    int localY = static_cast<int>(e.button.y) - absPos.y;
    
    int cellAreaX = getCellAreaX();
    int cellAreaY = getCellAreaY();
    
    // Check if the click was on a column header
    if (m_showColumnHeaders && localY < m_headerHeight && localX >= cellAreaX) {
        handleHeaderClick(localX, localY);
        return true;
    }
    
    if (localX < cellAreaX || localY < cellAreaY) {
        return false;
    }
    
    CellCoord cell = getCellAtPosition(localX, localY);
    if (!cell.isValid()) {
        return false;
    }

    if (!isRowEnabled(cell.row)) {
        return true;
    }
    
    if (m_onCellClick) {
        m_onCellClick(this, cell);
    }
    if (m_onCellClickWithId) {
        m_onCellClickWithId(this, cell, std::string(rowIdAt(cell.row)));
    }
    
    // Check for double click
    static Uint64 lastClickTime = 0;
    static CellCoord lastClickCell = CellCoord::invalid();
    Uint64 currentTime = SDL_GetTicks();
    
    if (currentTime - lastClickTime < 500 && cell == lastClickCell) {
        if (m_editable) {
            startEditing(cell.row, cell.col);
        }
        if (m_onCellDoubleClick) {
            m_onCellDoubleClick(this, cell);
        }
        if (m_onCellDoubleClickWithId) {
            m_onCellDoubleClickWithId(this, cell, std::string(rowIdAt(cell.row)));
        }
    } else {
        setSelectedCell(cell.row, cell.col);
        m_isSelecting = true;
        captureMouse();
    }
    
    lastClickTime = currentTime;
    lastClickCell = cell;
    return true;
}

bool StringGrid::handleMouseWheel(const SDL_Event& e) {
    int scrollAmount = static_cast<int>(e.wheel.y * 20.0f);
    
    if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
        scrollAmount = -scrollAmount;
    }
    
    int mouseX = static_cast<int>(e.wheel.mouse_x);
    int mouseY = static_cast<int>(e.wheel.mouse_y);
    auto absPos = getAbsolutePosition();
    
    if (mouseX < absPos.x || mouseX >= absPos.x + m_width ||
        mouseY < absPos.y || mouseY >= absPos.y + m_height) {
        return false;
    }
    
    int maxVScroll = std::max(0, getTotalContentHeight() - getVisibleCellAreaHeight());
    m_vScrollOffset = std::clamp(m_vScrollOffset - scrollAmount, 0, maxVScroll);
    
    if (m_vSlider) {
        m_vSlider->setValue(m_vScrollOffset);
    }
    return true;
}

std::optional<size_t> StringGrid::findNextEnabledRow(size_t from, int direction) const {
    if (direction > 0) {
        for (size_t r = from + 1; r < m_rows.size(); ++r) {
            if (isRowEnabled(r)) {
                return r;
            }
        }
    } else if (direction < 0) {
        for (size_t r = from; r > 0; --r) {
            if (isRowEnabled(r - 1)) {
                return r - 1;
            }
        }
    }
    return std::nullopt;
}

std::optional<size_t> StringGrid::findFirstEnabledRow() const {
    for (size_t r = 0; r < m_rows.size(); ++r) {
        if (isRowEnabled(r)) {
            return r;
        }
    }
    return std::nullopt;
}

std::optional<size_t> StringGrid::findLastEnabledRow() const {
    for (size_t r = m_rows.size(); r > 0; --r) {
        if (isRowEnabled(r - 1)) {
            return r - 1;
        }
    }
    return std::nullopt;
}

namespace {

std::string lowercaseAscii(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        if (ch >= 'A' && ch <= 'Z') {
            out.push_back(static_cast<char>(ch - 'A' + 'a'));
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

} // namespace

std::optional<size_t> StringGrid::findTypeaheadMatch(const std::string& query, size_t startRow) const {
    if (query.empty() || m_rows.empty()) {
        return std::nullopt;
    }
    const std::string needle = lowercaseAscii(query);
    const size_t count = m_rows.size();
    for (size_t offset = 0; offset < count; ++offset) {
        const size_t row = (startRow + offset) % count;
        if (!isRowEnabled(row)) {
            continue;
        }
        for (const auto& cell : m_rows[row].cells) {
            if (cell.empty()) {
                continue;
            }
            const std::string haystack = lowercaseAscii(cell);
            if (haystack.starts_with(needle)) {
                return row;
            }
        }
    }
    return std::nullopt;
}

bool StringGrid::handleKeyboard(const SDL_Event& e) {
    // Handle Ctrl+C - copy selection to clipboard
    if (e.key.key == SDLK_C && ((SDL_GetModState() & SDL_KMOD_CTRL) || (e.key.mod & SDL_KMOD_CTRL))) {
        copySelectionToClipboard();
        return true;
    }

    if ((e.key.key >= 32 && e.key.key <= 126) &&
        (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) == 0) {
        if (m_rows.empty()) {
            return false;
        }
        const Uint64 now = SDL_GetTicks();
        if (now - m_typeaheadLastTick > 500) {
            m_typeaheadBuffer.clear();
        }
        m_typeaheadLastTick = now;
        char ch = static_cast<char>(e.key.key);
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
        m_typeaheadBuffer.push_back(ch);

        size_t startRow = 0;
        if (m_selectedCell) {
            startRow = (m_selectedCell->row + 1) % m_rows.size();
        }
        if (auto match = findTypeaheadMatch(m_typeaheadBuffer, startRow)) {
            const size_t col = m_selectedCell && m_selectedCell->col < m_columnWidths.size()
                ? m_selectedCell->col : 0;
            if (!m_columnWidths.empty()) {
                setSelectedCell(*match, col);
            }
            return true;
        }
        return true;
    }
    
    if (!m_selectedCell) {
        return false;
    }
    
    bool handled = false;
    size_t newRow = m_selectedCell->row;
    size_t newCol = m_selectedCell->col;
    
    switch (e.key.key) {
        case SDLK_UP:
            if (newRow > 0) {
                if (auto target = findNextEnabledRow(newRow, -1)) {
                    newRow = *target;
                    handled = true;
                }
            }
            break;
        case SDLK_DOWN:
            if (newRow < m_rows.size() - 1) {
                if (auto target = findNextEnabledRow(newRow, 1)) {
                    newRow = *target;
                    handled = true;
                }
            }
            break;
        case SDLK_LEFT:
            if (newCol > 0) {
                --newCol;
                handled = true;
            }
            break;
        case SDLK_RIGHT:
            if (newCol < m_columnWidths.size() - 1) {
                ++newCol;
                handled = true;
            }
            break;
        case SDLK_HOME:
            if (auto target = findFirstEnabledRow()) {
                newRow = *target;
                handled = true;
            }
            break;
        case SDLK_END:
            if (auto target = findLastEnabledRow()) {
                newRow = *target;
                handled = true;
            }
            break;
        case SDLK_PAGEUP:
        case SDLK_PAGEDOWN: {
            const int pageRows = std::max(1, getVisibleCellAreaHeight() / std::max(1, m_rowHeight));
            const int direction = (e.key.key == SDLK_PAGEUP) ? -1 : 1;
            for (int step = 0; step < pageRows; ++step) {
                auto target = findNextEnabledRow(newRow, direction);
                if (!target) {
                    break;
                }
                newRow = *target;
                handled = true;
            }
            break;
        }
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (m_onCellActivate || m_onCellActivateWithId) {
                if (m_onCellActivate) {
                    m_onCellActivate(this, *m_selectedCell);
                }
                if (m_onCellActivateWithId) {
                    m_onCellActivateWithId(this, *m_selectedCell,
                                           std::string(rowIdAt(m_selectedCell->row)));
                }
                handled = true;
            } else if (m_editable && !m_isEditing) {
                startEditing(m_selectedCell->row, m_selectedCell->col);
                handled = true;
            }
            break;
        case SDLK_ESCAPE:
            if (m_isEditing) {
                stopEditing();
                handled = true;
            }
            break;
        default:
            break;
    }
    
    if (handled && (newRow != m_selectedCell->row || newCol != m_selectedCell->col)) {
        setSelectedCell(newRow, newCol);
    }
    
    return handled;
}

void StringGrid::copySelectionToClipboard() {
    if (!m_selectedCell) {
        return;
    }
    
    std::string clipboardText;
    
    // Determine the range to copy
    SelectionRange range;
    if (m_selectionStart && m_selectionEnd) {
        range = SelectionRange{m_selectionStart.value(), m_selectionEnd.value()}.normalized();
    } else {
        range = {m_selectedCell.value(), m_selectedCell.value()};
    }
    
    // Build the clipboard text
    for (size_t row = range.start.row; row <= range.end.row; ++row) {
        for (size_t col = range.start.col; col <= range.end.col; ++col) {
            if (col < m_rows[row].cells.size()) {
                clipboardText += m_rows[row].cells[col];
            }
            if (col < range.end.col) {
                clipboardText += "\t";  // Tab as column separator
            }
        }
        if (row < range.end.row) {
            clipboardText += "\n";  // Newline as row separator
        }
    }
    
    SDL_SetClipboardText(clipboardText.c_str());
}

void StringGrid::handleHeaderClick(int localX, int localY) {
    if (!m_showColumnHeaders) {
        return;
    }
    
    int cellAreaX = getCellAreaX();
    
    // Check if the click was in the column headers area
    if (localY < 0 || localY >= m_headerHeight || localX < cellAreaX) {
        return;
    }
    
    // Find the column
    int x = cellAreaX - m_hScrollOffset;
    for (size_t col = 0; col < m_columnWidths.size(); ++col) {
        int colWidth = m_columnWidths[col];
        if (localX >= x && localX < x + colWidth) {
            // Sort cycle: None -> Ascending -> Descending -> None
            if (m_sortColumn == col) {
                switch (m_sortDirection) {
                    case SortDirection::None:
                        m_sortDirection = SortDirection::Ascending;
                        break;
                    case SortDirection::Ascending:
                        m_sortDirection = SortDirection::Descending;
                        break;
                    case SortDirection::Descending:
                        m_sortDirection = SortDirection::None;
                        m_sortColumn = SIZE_MAX;
                        break;
                }
            } else {
                m_sortColumn = col;
                m_sortDirection = SortDirection::Ascending;
            }
            
            // Perform the sort
            if (m_sortDirection != SortDirection::None) {
                sortByColumn(m_sortColumn, m_sortDirection);
            }
            return;
        }
        x += colWidth;
    }
}

// Event handling
bool StringGrid::handleSelf(const SDL_Event& e) {
    if (!m_enabled || !m_visible) {
        return false;
    }

    // Base self pass (hover/press); children (scroll sliders) already ran in
    // propagateToChildren(), so their events never reach this block.
    Panel::handleSelf(e);

    // Cell editor is an overlay-owned TextInput, not a child: keep dispatching
    // to it, and close it on a click outside its cell.
    if (m_isEditing && m_cellEditor) {
        if (m_cellEditor->handleEvent(e)) {
            return true;
        }
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            SDL_Rect cellRect = getCellRect(m_editingCell.row, m_editingCell.col);
            auto absPos = getAbsolutePosition();
            SDL_Rect absCellRect = {absPos.x + cellRect.x, absPos.y + cellRect.y, cellRect.w, cellRect.h};
            SDL_Point mousePoint = {static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
            if (!SDL_PointInRect(&mousePoint, &absCellRect)) {
                stopEditing();
            }
        }
    }

    switch (e.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button == SDL_BUTTON_LEFT) {
                if (handleMouseButtonDown(e)) {
                    return true;
                }
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button == SDL_BUTTON_LEFT) {
                const bool wasSelecting = m_isSelecting;
                m_isSelecting = false;
                // The manager also auto-releases on LMB up; the helper only
                // acts when this grid still owns the capture.
                releaseMouse();
                if (wasSelecting) return true;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            if (handleMouseWheel(e)) {
                return true;
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            if (m_isEditing) {
                // The cell editor owns keyboard input while editing. TextInput
                // leaves printable KEY_DOWN unconsumed (text arrives through
                // TEXT_INPUT), so consume keys here instead of letting grid
                // navigation/typeahead change the selection under the editor.
                if (e.key.key == SDLK_ESCAPE) {
                    stopEditing();
                }
                return true;
            }
            if (handleKeyboard(e)) {
                return true;
            }
            break;
        default:
            break;
    }

    return false;
}

bool StringGrid::onDragMove(int x, int y) {
    if (!m_isSelecting) {
        return false;
    }

    auto absPos = getAbsolutePosition();
    int localX = x - absPos.x;
    int localY = y - absPos.y;

    CellCoord cell = getCellAtPosition(localX, localY);
    if (cell.isValid() && m_selectedCell && isRowEnabled(cell.row)) {
        m_selectionEnd = cell;
        const SelectionRange range{m_selectionStart.value_or(*m_selectedCell), m_selectionEnd.value()};
        emitSelectionChanged(range, std::string(rowIdAt(m_selectionStart.value_or(*m_selectedCell).row)));
    }
    return true;
}

bool StringGrid::hasContextMenu() const {
    return !m_rows.empty() && !m_columnWidths.empty();
}

bool StringGrid::requestContextMenu(int x, int y) {
    auto absPos = getAbsolutePosition();
    CellCoord cell = getCellAtPosition(x - absPos.x, y - absPos.y);
    if (cell.isValid() && isRowEnabled(cell.row)) {
        setSelectedCell(cell.row, cell.col);
    }
    if (!m_selectedCell) {
        return false;
    }

    StringGrid* self = this;
    GUIManager& mgr = m_manager;
    std::vector<ContextMenuItem> items;
    items.emplace_back("Copy", [self, &mgr]() {
        if (mgr.isElementAlive(self)) self->copySelectionToClipboard();
    });
    mgr.showContextMenu(items, static_cast<float>(x), static_cast<float>(y));
    return true;
}

// Direct rendering
void StringGrid::drawDirect(SDL_Renderer* renderer) {
    const Style& style = getComposedStyleRef(m_state);
    
    SDL_Color cellBackgroundColor = style.backgroundColor.value_or(m_cellBackgroundColor);
    SDL_Color textColor = style.textColor.value_or(m_textColor);
    SDL_Color gridLineColor = style.borderColor.value_or(m_gridLineColor);
    SDL_Color headerTextColor = style.textColor.value_or(m_headerTextColor);
    
    SDL_Color headerBackgroundColor = {
        static_cast<Uint8>(std::max(0, cellBackgroundColor.r - 15)),
        static_cast<Uint8>(std::max(0, cellBackgroundColor.g - 15)),
        static_cast<Uint8>(std::max(0, cellBackgroundColor.b - 15)),
        cellBackgroundColor.a
    };
    
    auto absPos = getAbsolutePosition();
    int offsetX = absPos.x;
    int offsetY = absPos.y;

    auto font = m_manager.getFontManager().loadFont(
        style.fontName.value_or(constants::kDefaultFontPath),
        DEFAULT_FONT_SIZE);
    // Leases persist across frames; rebuild only when font/colors changed.
    ensureTextTextureStyle(font, textColor, headerTextColor);
    
    // Entry clip (element ∩ ancestors/viewport, set by GUIElement::render).
    // drawDirect must leave the renderer with exactly this clip.
    ScopedRenderClip entryClip(renderer);

    drawBackgroundAndBorder(renderer);
    
    int cellAreaX = getCellAreaX();
    int cellAreaY = getCellAreaY();
    int cellAreaWidth = getVisibleCellAreaWidth();
    int cellAreaHeight = getVisibleCellAreaHeight();
    
    SDL_Rect cellClipRect = {offsetX + cellAreaX, offsetY + cellAreaY, cellAreaWidth, cellAreaHeight};
    bool cellsVisible = true;
    if (entryClip.enabled()) {
        SDL_Rect clipped;
        const SDL_Rect savedEntryClip = entryClip.rect();
        if (SDL_GetRectIntersection(&cellClipRect, &savedEntryClip, &clipped)) {
            cellClipRect = clipped;
        } else {
            cellsVisible = false;
        }
    }
    if (cellsVisible) {
        // One clip for the whole cell area (drawCell no longer toggles it).
        SDL_SetRenderClipRect(renderer, &cellClipRect);
        VisibleRange range = calculateVisibleRange();
        drawCells(renderer, offsetX, offsetY, cellBackgroundColor, textColor, range, font);
        drawSelection(renderer, offsetX, offsetY);
    }
    
    // Headers/lines are NOT clipped to the cell area, only to the entry clip.
    entryClip.restore();
    
    if (m_showColumnHeaders) {
        drawColumnHeaders(renderer, offsetX, offsetY, headerBackgroundColor, headerTextColor, gridLineColor, font);
    }
    
    if (m_showRowHeaders) {
        drawRowHeaders(renderer, offsetX, offsetY, headerBackgroundColor, headerTextColor, gridLineColor, font);
    }
    
    drawGridLines(renderer, offsetX, offsetY, gridLineColor);
}

// Drawing helper methods
void StringGrid::drawCells(SDL_Renderer* renderer, int offsetX, int offsetY,
                           SDL_Color cellBackgroundColor, SDL_Color textColor,
                           const VisibleRange& range, const SharedFont& font) {
    int cellAreaY = getCellAreaY();
    int rowY = cellAreaY - m_vScrollOffset + (range.startRow * m_rowHeight);
    
    for (int row = range.startRow; row < range.endRow && static_cast<size_t>(row) < m_rows.size(); ++row) {
        int colX = getColumnX(static_cast<size_t>(range.startCol));
        
        for (int col = range.startCol; col < range.endCol && static_cast<size_t>(col) < m_columnWidths.size(); ++col) {
            int colWidth = static_cast<int>(m_columnWidths[static_cast<size_t>(col)]);
            drawCell(renderer, static_cast<size_t>(row), static_cast<size_t>(col),
                    offsetX + colX, offsetY + rowY, colWidth, m_rowHeight,
                    cellBackgroundColor, textColor, font);
            colX += colWidth;
        }
        rowY += m_rowHeight;
    }
}

// Helper methods
void StringGrid::setupSliders() {
    int sliderX = m_width - m_sliderWidth;
    int sliderY = m_showColumnHeaders ? m_headerHeight : 0;
    int sliderHeight = m_height - sliderY - m_sliderWidth;
    
    auto vSlider = std::make_unique<Slider>(m_manager, sliderX, sliderY, 
                                             m_sliderWidth, sliderHeight,
                                             0, 1000, 0, Orientation::Vertical);
    m_vSlider = vSlider.get();
    m_vSlider->setVisible(m_vScrollEnabled);
    m_vSlider->setOnChangeCallback([this](GUIElement*) {
        m_vScrollOffset = m_vSlider->getValue();
    });
    addChild(std::move(vSlider));
    
    int hSliderY = m_height - m_sliderWidth;
    int hSliderX = m_showRowHeaders ? m_rowHeaderWidth : 0;
    int sliderWidth = m_width - hSliderX - m_sliderWidth;
    
    auto hSlider = std::make_unique<Slider>(m_manager, hSliderX, hSliderY,
                                             sliderWidth, m_sliderWidth,
                                             0, 1000, 0, Orientation::Horizontal);
    m_hSlider = hSlider.get();
    m_hSlider->setVisible(m_hScrollEnabled);
    m_hSlider->setOnChangeCallback([this](GUIElement*) {
        m_hScrollOffset = m_hSlider->getValue();
    });
    addChild(std::move(hSlider));
    
    updateSliderRanges();
}

void StringGrid::updateSliderRanges() {
    int totalWidth = getTotalContentWidth();
    int totalHeight = getTotalContentHeight();
    int visibleWidth = getVisibleCellAreaWidth();
    int visibleHeight = getVisibleCellAreaHeight();
    
    if (m_vSlider && m_vScrollEnabled) {
        int maxVScroll = std::max(0, totalHeight - visibleHeight);
        m_vSlider->setRange(0, maxVScroll);
        m_vSlider->setValue(std::min(m_vScrollOffset, maxVScroll));
    }
    
    if (m_hSlider && m_hScrollEnabled) {
        int maxHScroll = std::max(0, totalWidth - visibleWidth);
        m_hSlider->setRange(0, maxHScroll);
        m_hSlider->setValue(std::min(m_hScrollOffset, maxHScroll));
    }
}

int StringGrid::getTotalContentWidth() const {
    int width = 0;
    for (int w : m_columnWidths) {
        width += w;
    }
    return width;
}

int StringGrid::getTotalContentHeight() const {
    return static_cast<int>(m_rows.size()) * m_rowHeight;
}

int StringGrid::getVisibleCellAreaWidth() const {
    int width = m_width;
    if (m_showRowHeaders) {
        width -= m_rowHeaderWidth;
    }
    if (m_vSlider && m_vScrollEnabled) {
        width -= m_sliderWidth;
    }
    return std::max(0, width);
}

int StringGrid::getVisibleCellAreaHeight() const {
    int height = m_height;
    if (m_showColumnHeaders) {
        height -= m_headerHeight;
    }
    if (m_hSlider && m_hScrollEnabled) {
        height -= m_sliderWidth;
    }
    return std::max(0, height);
}

int StringGrid::getVerticalSliderMax() const {
    if (!m_vSlider || !m_vScrollEnabled) {
        return 0;
    }
    return m_vSlider->getMax();
}

// Helper methods for position calculations
int StringGrid::getColumnX(size_t col) const {
    int x = getCellAreaX() - m_hScrollOffset;
    for (size_t c = 0; c < col; ++c) {
        x += m_columnWidths[c];
    }
    return x;
}

int StringGrid::getRowY(size_t row) const {
    return getCellAreaY() - m_vScrollOffset + static_cast<int>(row) * m_rowHeight;
}

int StringGrid::getCellAreaX() const {
    return m_showRowHeaders ? m_rowHeaderWidth : 0;
}

int StringGrid::getCellAreaY() const {
    return m_showColumnHeaders ? m_headerHeight : 0;
}

VisibleRange StringGrid::calculateVisibleRange() const {
    VisibleRange range;
    range.endRow = static_cast<int>(m_rows.size());
    range.endCol = static_cast<int>(m_columnWidths.size());
    
    int cellAreaX = getCellAreaX();
    int cellAreaY = getCellAreaY();
    int cellAreaWidth = getVisibleCellAreaWidth();
    int cellAreaHeight = getVisibleCellAreaHeight();
    
    // Calculate start column
    int colOffset = -m_hScrollOffset;
    for (size_t col = 0; col < m_columnWidths.size(); ++col) {
        int colWidth = m_columnWidths[col];
        if (colOffset + colWidth >= cellAreaX) {
            range.startCol = static_cast<int>(col);
            break;
        }
        colOffset += colWidth;
    }
    
    // Calculate end column
    colOffset = -m_hScrollOffset;
    for (size_t col = 0; col < m_columnWidths.size(); ++col) {
        colOffset += m_columnWidths[col];
        if (colOffset > cellAreaX + cellAreaWidth) {
            range.endCol = static_cast<int>(col);
            break;
        }
    }
    
    // Calculate start row
    int rowY = cellAreaY - m_vScrollOffset;
    for (size_t row = 0; row < m_rows.size(); ++row) {
        if (rowY + m_rowHeight >= cellAreaY) {
            range.startRow = static_cast<int>(row);
            break;
        }
        rowY += m_rowHeight;
    }
    
    // Calculate end row
    rowY = cellAreaY - m_vScrollOffset;
    for (size_t row = 0; row < m_rows.size(); ++row) {
        rowY += m_rowHeight;
        if (rowY > cellAreaY + cellAreaHeight) {
            range.endRow = static_cast<int>(row);
            break;
        }
    }
    
    return range;
}

CellCoord StringGrid::getCellAtPosition(int x, int y) const {
    int cellAreaX = getCellAreaX();
    int cellAreaY = getCellAreaY();
    
    if (x < cellAreaX || y < cellAreaY) {
        return CellCoord::invalid();
    }
    
    // Find column
    int colX = cellAreaX - m_hScrollOffset;
    size_t col = 0;
    for (; col < m_columnWidths.size(); ++col) {
        int colEnd = colX + static_cast<int>(m_columnWidths[col]);
        if (x >= colX && x < colEnd) {
            break;
        }
        colX = colEnd;
    }
    
    if (col >= m_columnWidths.size()) {
        return CellCoord::invalid();
    }
    
    // Find row
    int rowY = cellAreaY - m_vScrollOffset;
    size_t row = 0;
    for (; row < m_rows.size(); ++row) {
        int rowEnd = rowY + m_rowHeight;
        if (y >= rowY && y < rowEnd) {
            break;
        }
        rowY = rowEnd;
    }
    
    if (row >= m_rows.size()) {
        return CellCoord::invalid();
    }
    
    return {row, col};
}

SDL_Rect StringGrid::getCellRect(size_t row, size_t col) const {
    return {getColumnX(col), getRowY(row), m_columnWidths[col], m_rowHeight};
}

namespace {

SDL_Color dimColor(SDL_Color color, float factor) {
    color.r = static_cast<Uint8>(std::clamp(static_cast<int>(color.r * factor), 0, 255));
    color.g = static_cast<Uint8>(std::clamp(static_cast<int>(color.g * factor), 0, 255));
    color.b = static_cast<Uint8>(std::clamp(static_cast<int>(color.b * factor), 0, 255));
    return color;
}

} // namespace

void StringGrid::drawCell(SDL_Renderer* renderer, size_t row, size_t col,
                         int screenX, int screenY, int width, int height,
                         SDL_Color cellBackgroundColor, SDL_Color textColor, const SharedFont& font) {
    const RowMetadata* rowMeta = row < m_rows.size() ? &m_rows[row].metadata : nullptr;
    const CellMetadata* cellMeta = cellMetadataAt(row, col);
    const bool enabled = !rowMeta || rowMeta->enabled;

    SDL_Color effectiveBackground = cellBackgroundColor;
    if (cellMeta && cellMeta->backgroundColor) {
        effectiveBackground = *cellMeta->backgroundColor;
    } else if (rowMeta && rowMeta->backgroundColor) {
        effectiveBackground = *rowMeta->backgroundColor;
    }
    SDL_Color effectiveTextColor = textColor;
    if (cellMeta && cellMeta->textColor) {
        effectiveTextColor = *cellMeta->textColor;
    } else if (rowMeta && rowMeta->textColor) {
        effectiveTextColor = *rowMeta->textColor;
    }
    if (!enabled) {
        effectiveBackground = dimColor(effectiveBackground, 0.82f);
        effectiveTextColor = dimColor(effectiveTextColor, 0.5f);
    }

    SetDrawColor(renderer, effectiveBackground);
    SDL_Rect cellRect = {screenX, screenY, width, height};
    RenderFillRect(renderer, cellRect);

    int textOffset = 0;
    const std::optional<std::string>* icon = nullptr;
    if (cellMeta && cellMeta->icon && !cellMeta->icon->empty()) {
        icon = &cellMeta->icon;
    } else if (rowMeta && rowMeta->icon && !rowMeta->icon->empty()) {
        icon = &rowMeta->icon;
    }
    if (icon) {
        TextureManager& tm = m_manager.getTextureManager();
        SharedTexture texture = tm.hasTexture(**icon) ? tm.getTexture(**icon) : tm.loadTexture(**icon);
        if (texture) {
            int texW = TextureWidth(texture.get());
            int texH = TextureHeight(texture.get());
            if (texW > 0 && texH > 0) {
                const int maxH = std::max(1, height - 4);
                const int maxW = std::max(1, width - 8);
                int targetH = std::min(maxH, texH);
                int targetW = static_cast<int>(static_cast<int64_t>(texW) * targetH / texH);
                if (targetW > maxW) {
                    targetW = maxW;
                    targetH = std::max(1, static_cast<int>(static_cast<int64_t>(texH) * targetW / texW));
                }
                SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_BLEND);
                SDL_Rect iconRect = {screenX + 4, screenY + (height - targetH) / 2, targetW, targetH};
                RenderTexture(renderer, texture.get(), iconRect);
                textOffset = targetW + 4;
            }
        }
    }

    if (row < m_rows.size() && col < m_rows[row].cells.size() && !m_rows[row].cells[col].empty() && font) {
        // Lease per cell: acquired on first draw, reused across frames.
        TextureManager::TextLease& lease = cellLease(row, col);
        if (!lease) {
            lease = m_manager.getTextureManager().acquireTextTexture(
                m_rows[row].cells[col], font, effectiveTextColor);
        }
        if (lease) {
            int textWidth = TextureWidth(lease.get());
            int textHeight = TextureHeight(lease.get());

            int textX = screenX + 4 + textOffset;
            int textY = screenY + (height - textHeight) / 2;

            // No per-cell SDL_SetRenderClipRect (drawDirect set the cell-area clip
            // once). Crop the source rect instead, exactly like the cached blit.
            SDL_Rect destRect = {textX, textY, textWidth, textHeight};
            SDL_Rect textClip = {screenX + 2 + textOffset, screenY, width - 4 - textOffset, height};
            SDL_Rect visible;
            if (textClip.w > 0 && SDL_GetRectIntersection(&destRect, &textClip, &visible)) {
                SDL_Rect srcRect = {visible.x - textX, visible.y - textY, visible.w, visible.h};
                RenderTexture(renderer, lease.get(), &srcRect, &visible);
            }
        }
    }

    if (m_cellDrawHook) {
        // Clip the hook to this cell (intersected with the active cell-area /
        // entry clip) so decoration cannot bleed into neighboring cells; the
        // previous cell-area clip is restored before the next cell draws.
        ScopedRenderClip hookClip(renderer);
        if (hookClip.enabled()) {
            SDL_Rect cellClip{};
            const SDL_Rect savedClip = hookClip.rect();
            if (SDL_GetRectIntersection(&savedClip, &cellRect, &cellClip)) {
                SDL_SetRenderClipRect(renderer, &cellClip);
            } else {
                SDL_Rect emptyClip{cellRect.x, cellRect.y, 0, 0};
                SDL_SetRenderClipRect(renderer, &emptyClip);
            }
        } else {
            SDL_SetRenderClipRect(renderer, &cellRect);
        }
        m_cellDrawHook(this, renderer, CellCoord{row, col}, cellRect);
    }
}

void StringGrid::drawColumnHeaders(SDL_Renderer* renderer, int offsetX, int offsetY,
                                   SDL_Color headerBackgroundColor, SDL_Color headerTextColor,
                                   SDL_Color gridLineColor, const SharedFont& font) {
    // Highlight the active sort column
    if (m_sortDirection != SortDirection::None && m_sortColumn < m_columnWidths.size()) {
        int activeX = getCellAreaX() - m_hScrollOffset;
        for (size_t c = 0; c < m_sortColumn; ++c) {
            activeX += m_columnWidths[c];
        }
        if (activeX + static_cast<int>(m_columnWidths[m_sortColumn]) >= getCellAreaX()) {
            SDL_SetRenderDrawColor(renderer,
                static_cast<Uint8>(std::min(255, headerBackgroundColor.r + 30)),
                static_cast<Uint8>(std::min(255, headerBackgroundColor.g + 30)),
                static_cast<Uint8>(std::min(255, headerBackgroundColor.b + 30)),
                headerBackgroundColor.a);
            SDL_Rect activeRect = {offsetX + activeX, offsetY,
                                   static_cast<int>(m_columnWidths[m_sortColumn]), m_headerHeight};
            RenderFillRect(renderer, activeRect);
        }
    }
    
    SetDrawColor(renderer, headerBackgroundColor);
    int headerBgX = offsetX + getCellAreaX();
    SDL_Rect headerBgRect = {headerBgX, offsetY, getVisibleCellAreaWidth(), m_headerHeight};
    RenderFillRect(renderer, headerBgRect);
    
    int x = getCellAreaX() - m_hScrollOffset;
    for (size_t col = 0; col < m_columnWidths.size(); ++col) {
        int colWidth = m_columnWidths[col];
        
        if (x + colWidth >= getCellAreaX() && x < m_width - (m_vSlider ? m_sliderWidth : 0)) {
            SDL_Rect headerRect = {offsetX + x, offsetY, colWidth, m_headerHeight};
            RenderFillRect(renderer, headerRect);
            
            if (font && col < m_columnHeaders.size() && !m_columnHeaders[col].empty()) {
                std::string headerText = m_columnHeaders[col];
                
                if (m_sortColumn == col && m_sortDirection != SortDirection::None) {
                    headerText += (m_sortDirection == SortDirection::Ascending) ? " \u2191" : " \u2193";
                }
                
                if (col >= m_columnHeaderTextures.size()) {
                    m_columnHeaderTextures.resize(m_columnHeaders.size());
                }
                TextureManager::TextLease& lease = m_columnHeaderTextures[col];
                if (!lease) {
                    lease = m_manager.getTextureManager().acquireTextTexture(headerText, font, headerTextColor);
                }
                if (lease) {
                    int textWidth, textHeight;
                    { textWidth = TextureWidth(lease.get()); textHeight = TextureHeight(lease.get()); }
                    
                    if (textWidth > colWidth - 8) {
                        textWidth = colWidth - 8;
                    }
                    
                    int textX = offsetX + x + (colWidth - textWidth) / 2;
                    int textY = offsetY + (m_headerHeight - textHeight) / 2;
                    
                    SDL_Rect destRect = {textX, textY, textWidth, textHeight};
                    RenderTexture(renderer, lease.get(), destRect);
                }
            }
            
            SDL_SetRenderDrawColor(renderer, gridLineColor.r, gridLineColor.g,
                                   gridLineColor.b, gridLineColor.a);
            RenderLine(renderer, offsetX + x + colWidth - 1, offsetY,
                              offsetX + x + colWidth - 1, offsetY + m_headerHeight);
        }
        
        x += colWidth;
    }
    
    SetDrawColor(renderer, gridLineColor);
    int lineStartX = offsetX + getCellAreaX();
    int lineEndX = offsetX + m_width - (m_vSlider ? m_sliderWidth : 0);
    RenderLine(renderer, lineStartX, offsetY + m_headerHeight - 1,
                       lineEndX, offsetY + m_headerHeight - 1);
}

void StringGrid::drawRowHeaders(SDL_Renderer* renderer, int offsetX, int offsetY,
                                SDL_Color headerBackgroundColor, SDL_Color headerTextColor,
                                SDL_Color gridLineColor, const SharedFont& font) {
    SetDrawColor(renderer, headerBackgroundColor);
    int headerBgY = offsetY + getCellAreaY();
    SDL_Rect headerBgRect = {offsetX, headerBgY, m_rowHeaderWidth, getVisibleCellAreaHeight()};
    RenderFillRect(renderer, headerBgRect);
    
    int y = getCellAreaY() - m_vScrollOffset;
    for (size_t row = 0; row < m_rows.size(); ++row) {
        if (y + m_rowHeight >= getCellAreaY() && y < m_height - (m_hSlider ? m_sliderWidth : 0)) {
            SDL_Rect headerRect = {offsetX, offsetY + y, m_rowHeaderWidth, m_rowHeight};
            RenderFillRect(renderer, headerRect);
            
            if (font) {
                std::string rowLabel = std::to_string(row + 1);
                TextureManager::TextLease& lease = m_rows[row].headerTexture;
                if (!lease) {
                    lease = m_manager.getTextureManager().acquireTextTexture(rowLabel, font, headerTextColor);
                }
                if (lease) {
                    int textWidth, textHeight;
                    { textWidth = TextureWidth(lease.get()); textHeight = TextureHeight(lease.get()); }
                    
                    int textX = offsetX + (m_rowHeaderWidth - textWidth) / 2;
                    int textY = offsetY + y + (m_rowHeight - textHeight) / 2;
                    
                    SDL_Rect destRect = {textX, textY, textWidth, textHeight};
                    RenderTexture(renderer, lease.get(), destRect);
                }
            }
            
            SDL_SetRenderDrawColor(renderer, gridLineColor.r, gridLineColor.g,
                                   gridLineColor.b, gridLineColor.a);
            RenderLine(renderer, offsetX, offsetY + y + m_rowHeight - 1, 
                              offsetX + m_rowHeaderWidth, offsetY + y + m_rowHeight - 1);
        }
        y += m_rowHeight;
    }
    
    SetDrawColor(renderer, gridLineColor);
    int lineStartY = offsetY + getCellAreaY();
    int lineEndY = offsetY + m_height - (m_hSlider ? m_sliderWidth : 0);
    RenderLine(renderer, offsetX + m_rowHeaderWidth - 1, lineStartY,
                       offsetX + m_rowHeaderWidth - 1, lineEndY);
}

void StringGrid::drawSelection(SDL_Renderer* renderer, int offsetX, int offsetY) {
    if (!m_selectedCell) {
        return;
    }
    
    SelectionRange range;
    if (m_selectionStart && m_selectionEnd) {
        range = SelectionRange{m_selectionStart.value(), m_selectionEnd.value()}.normalized();
    } else {
        range = {m_selectedCell.value(), m_selectedCell.value()};
    }
    
    int startX = getColumnX(range.start.col);
    int startY = getRowY(range.start.row);
    
    int selWidth = 0;
    for (size_t col = range.start.col; col <= range.end.col; ++col) {
        selWidth += m_columnWidths[col];
    }
    
    int selHeight = static_cast<int>(range.end.row - range.start.row + 1) * m_rowHeight;
    
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SetDrawColor(renderer, m_selectionColor);
    SDL_Rect selRect = {offsetX + startX, offsetY + startY, selWidth, selHeight};
    RenderFillRect(renderer, selRect);

    SDL_Rect activeCellRect = getCellRect(m_selectedCell->row, m_selectedCell->col);
    SDL_Rect absCellRect = {offsetX + activeCellRect.x, offsetY + activeCellRect.y,
                            activeCellRect.w, activeCellRect.h};
    SetDrawColor(renderer, m_selectedCellBorderColor);
    RenderRect(renderer, absCellRect);

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

void StringGrid::drawGridLines(SDL_Renderer* renderer, int offsetX, int offsetY, SDL_Color gridLineColor) {
    int cellAreaX = getCellAreaX();
    int cellAreaY = getCellAreaY();
    int cellAreaWidth = getVisibleCellAreaWidth();
    int cellAreaHeight = getVisibleCellAreaHeight();
    
    SetDrawColor(renderer, gridLineColor);
    
    // Vertical lines
    int x = cellAreaX - m_hScrollOffset;
    for (size_t col = 0; col <= m_columnWidths.size(); ++col) {
        if (x >= cellAreaX && x <= cellAreaX + cellAreaWidth) {
            RenderLine(renderer, offsetX + x, offsetY + cellAreaY, 
                              offsetX + x, offsetY + cellAreaY + cellAreaHeight);
        }
        if (col < m_columnWidths.size()) {
            x += m_columnWidths[col];
        }
    }
    
    // Horizontal lines
    int y = cellAreaY - m_vScrollOffset;
    for (size_t row = 0; row <= m_rows.size(); ++row) {
        if (y >= cellAreaY && y <= cellAreaY + cellAreaHeight) {
            RenderLine(renderer, offsetX + cellAreaX, offsetY + y, 
                              offsetX + cellAreaX + cellAreaWidth, offsetY + y);
        }
        y += m_rowHeight;
    }
}

void StringGrid::ensureCellVisible(size_t row, size_t col) {
    int cellAreaWidth = getVisibleCellAreaWidth();
    int cellAreaHeight = getVisibleCellAreaHeight();
    
    int cellX = 0;
    for (size_t c = 0; c < col; ++c) {
        cellX += m_columnWidths[c];
    }
    int cellY = static_cast<int>(row) * m_rowHeight;
    int cellWidth = m_columnWidths[col];
    int cellHeight = m_rowHeight;
    
    if (cellX < m_hScrollOffset) {
        m_hScrollOffset = cellX;
    } else if (cellX + cellWidth > m_hScrollOffset + cellAreaWidth) {
        m_hScrollOffset = cellX + cellWidth - cellAreaWidth;
    }
    
    if (cellY < m_vScrollOffset) {
        m_vScrollOffset = cellY;
    } else if (cellY + cellHeight > m_vScrollOffset + cellAreaHeight) {
        m_vScrollOffset = cellY + cellHeight - cellAreaHeight;
    }
    
    if (m_hSlider) {
        m_hSlider->setValue(m_hScrollOffset);
    }
    if (m_vSlider) {
        m_vSlider->setValue(m_vScrollOffset);
    }
}
