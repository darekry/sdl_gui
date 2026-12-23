#pragma once

#include "string_grid.hpp"

#include "std.hpp"

class ListView : public StringGrid {
public:
    using RowCallback = std::function<void(ListView*, size_t)>;
    using RowIdCallback = std::function<void(ListView*, size_t, const std::string&)>;

    struct Item {
        std::string text;
        RowMetadata metadata;
    };

    ListView(GUIManager& manager, int x, int y, int width, int height);

    ~ListView() override = default;

    void addItem(const std::string& text);
    void addItem(const Item& item);
    void addItem(const std::string& text, const RowMetadata& metadata);
    void insertItem(size_t index, const std::string& text);
    void insertItem(size_t index, const Item& item);
    void removeItem(size_t index);
    void clearItems();
    [[nodiscard]] size_t getItemCount() const;
    [[nodiscard]] std::string_view getItem(size_t index) const;
    void setItem(size_t index, const std::string& text);
    void updateItem(size_t index, const Item& item);
    void setItemMetadata(size_t index, const RowMetadata& metadata);
    void setItems(std::vector<Item> items);

    void setSelectedRow(size_t row);
    [[nodiscard]] std::optional<size_t> getSelectedRow() const;
    void clearSelection();

    void setOnRowClick(RowCallback callback);
    void setOnRowDoubleClick(RowCallback callback);
    void setOnRowActivate(RowCallback callback);
    void setOnRowClickWithId(RowIdCallback callback);
    void setOnRowDoubleClickWithId(RowIdCallback callback);
    void setOnRowActivateWithId(RowIdCallback callback);
    void setOnRowSelectionChange(RowCallback callback);
    void setOnRowSelectionChangeWithId(RowIdCallback callback);

    [[nodiscard]] ComponentType getComponentTypeId() const override;
    bool handleSelf(const SDL_Event& e) override;

protected:
    void onSelectionDidChange(const std::optional<SelectionRange>& range, const std::string& rowId) override;

private:
    RowCallback m_onRowClick;
    RowCallback m_onRowDoubleClick;
    RowCallback m_onRowActivate;
    RowIdCallback m_onRowClickWithId;
    RowIdCallback m_onRowDoubleClickWithId;
    RowIdCallback m_onRowActivateWithId;
    RowCallback m_onRowSelectionChange;
    RowIdCallback m_onRowSelectionChangeWithId;
};