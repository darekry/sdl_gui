#include "list_view.hpp"
#include "gui_manager.hpp"

#include "std.hpp"

ListView::ListView(GUIManager& manager, int x, int y, int width, int height)
    : StringGrid(manager, x, y, width, height, 0, 1) {
    
    setShowRowHeaders(false);
    setShowColumnHeaders(false);
    setHorizontalScrollEnabled(false);
    
    // Calculate proper column width accounting for slider
    // StringGrid has slider width ~16px on the right side
    int actualWidth = width - 16;  // Leave space for vertical slider
    setColumnWidth(0, actualWidth);
    
    setOnCellClickWithId([this](StringGrid*, CellCoord cell, const std::string& rowId) {
        emitRowClick(cell.row, rowId);
    });
    setOnCellDoubleClickWithId([this](StringGrid*, CellCoord cell, const std::string& rowId) {
        emitRowDoubleClick(cell.row, rowId);
        emitRowActivate(cell.row, rowId);
    });
}

void ListView::emitRowClick(size_t row, const std::string& rowId) {
    if (m_onRowClick) {
        m_onRowClick(this, row);
    }
    if (m_onRowClickWithId) {
        m_onRowClickWithId(this, row, rowId);
    }
}

void ListView::emitRowDoubleClick(size_t row, const std::string& rowId) {
    if (m_onRowDoubleClick) {
        m_onRowDoubleClick(this, row);
    }
    if (m_onRowDoubleClickWithId) {
        m_onRowDoubleClickWithId(this, row, rowId);
    }
}

void ListView::emitRowActivate(size_t row, const std::string& rowId) {
    if (m_onRowActivate) {
        m_onRowActivate(this, row);
    }
    if (m_onRowActivateWithId) {
        m_onRowActivateWithId(this, row, rowId);
    }
}

ListView::Item makeListViewItem(std::string text, RowMetadata metadata) {
    return ListView::Item{std::move(text), std::move(metadata)};
}

void ListView::addItem(const std::string& text) {
    insertRow(getRowCount(), {text});
}

void ListView::addItem(const Item& item) {
    insertRow(getRowCount(), {item.text}, item.metadata);
}

void ListView::addItem(const std::string& text, const RowMetadata& metadata) {
    insertRow(getRowCount(), {text}, metadata);
}

void ListView::insertItem(size_t index, const std::string& text) {
    insertRow(index, {text});
}

void ListView::insertItem(size_t index, const Item& item) {
    insertRow(index, {item.text}, item.metadata);
}

void ListView::removeItem(size_t index) {
    removeRow(index);
}

void ListView::setItems(std::vector<Item> items) {
    std::vector<GridRow> rows;
    rows.reserve(items.size());
    for (auto& item : items) {
        GridRow row;
        row.cells.push_back(std::move(item.text));
        row.metadata = std::move(item.metadata);
        rows.push_back(std::move(row));
    }
    StringGrid::setRows(std::move(rows));
}

void ListView::updateItem(size_t index, const Item& item) {
    if (index >= getItemCount()) {
        return;
    }
    setItem(index, item.text);
    setItemMetadata(index, item.metadata);
}

void ListView::setItemMetadata(size_t index, const RowMetadata& metadata) {
    setRowMetadata(index, metadata);
}

void ListView::clearItems() {
    clear();
}

size_t ListView::getItemCount() const {
    return getRowCount();
}

std::string_view ListView::getItem(size_t index) const {
    return getCellText(index, 0);
}

void ListView::setItem(size_t index, const std::string& text) {
    setCellText(index, 0, text);
}

void ListView::setSelectedRow(size_t row) {
    if (row < getRowCount()) {
        StringGrid::setSelectedCell(row, 0);
    }
}

std::optional<size_t> ListView::getSelectedRow() const {
    auto cell = StringGrid::getSelectedCell();
    if (cell && cell->row != SIZE_MAX) {
        return cell->row;
    }
    return std::nullopt;
}

void ListView::clearSelection() {
    StringGrid::clearSelection();
}

void ListView::setOnRowClick(RowCallback callback) {
    m_onRowClick = std::move(callback);
}

void ListView::setOnRowDoubleClick(RowCallback callback) {
    m_onRowDoubleClick = std::move(callback);
}

void ListView::setOnRowActivate(RowCallback callback) {
    m_onRowActivate = std::move(callback);
}

void ListView::setOnRowClickWithId(RowIdCallback callback) {
    m_onRowClickWithId = std::move(callback);
}

void ListView::setOnRowDoubleClickWithId(RowIdCallback callback) {
    m_onRowDoubleClickWithId = std::move(callback);
}

void ListView::setOnRowActivateWithId(RowIdCallback callback) {
    m_onRowActivateWithId = std::move(callback);
}

ComponentType ListView::getComponentTypeId() const {
    return ComponentType::ListView;
}

bool ListView::handleSelf(const SDL_Event& e) {
    if (e.type == SDL_EVENT_KEY_DOWN) {
        switch (e.key.key) {
            case SDLK_LEFT:
            case SDLK_RIGHT:
                // Horizontal navigation is left to the focus policy.
                return false;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                if (m_onRowActivate || m_onRowActivateWithId) {
                    auto selected = getSelectedRow();
                    if (selected && isRowEnabled(*selected)) {
                        emitRowActivate(*selected, std::string(getRowId(*selected)));
                        return true;
                    }
                }
                break;
            default:
                break;
        }
    }

    return StringGrid::handleSelf(e);
}