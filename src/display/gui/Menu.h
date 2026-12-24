#pragma once

#include "display/gui/Widget.h"

namespace craft {

    /**
     * @brief One item of a Menu.
     * The items of a menu form a linked list.
     */
    class MenuItem : public LinkedList<MenuItem>, public MemoryPool<MenuItem> {
    public:
        /**
         * @brief The title to display in the menu
         */
        char* title = nullptr;
        /**
         * @brief A shorter acronym to display if the title does not fit
         */
        char* acronym = nullptr;
        /**
         * @brief The index of the icon (0 = no icon)
         */
        int icon = 0;
        /**
         * @brief The event to dispatch when this menu item is selected
         */
        uint32_t event = 0;
        /**
         * @brief A data pointer stored with the item
         */
        void* eventData = nullptr;
    };

    /**
     * @brief A GUI widget that holds a list of menu items
     */
    class Menu : public Widget, public MemoryPool<Menu> {
    public:
        /**
         * @brief Construct a new Menu object
         */
        Menu();

        /**
         * Reset the object back to default settings
         */
        void reset();

        /**
         * @brief Add a user-defined menu item
         *
         * @param title The title to display in the menu
         * @param acronym A shorter acronym to display if the title does not fit
         * @param icon The index of the icon (0 = no icon). @see style->icons
         * @param event The event to dispatch when this menu item is selected
         * @param eventData A data pointer stored with the item. The pointer is stored, not the data it points to
         */
        void add(char* title, char* acronym, int icon, uint32_t event, void* eventData);

        /**
         * @brief Remove all menu items that have the title
         * @param title The title
         */
        void remove(char* title);

        /**
         * @brief Remove a menu item by its position in the menu
         * @param index The position of the item. The first item is 0
         */
        void remove(int index);

        /**
         * @brief Remove all menu items that have the event data pointer
         * @param eventData The data pointer
         */
        void remove(void* eventData);

        /**
         * @brief Remove all menu items from the menu
         */
        void clear();

    protected:
        /**
         * @brief Add a menu item to the end of the list of items
         * @param item The item to add
         */
        void add(MenuItem* item);

        /**
         * @brief Remove a menu item.
         * This method is declared, but Menu.cpp has no implementation of it.
         * @param item The item to remove
         */
        void remove(MenuItem* item);

        /**
         * @brief The items in the menu
         */
        MenuItem* _items = nullptr;

        /**
         * @brief The currently active item
         */
        MenuItem* _activeItem = nullptr;
    };

} // namespace craft
