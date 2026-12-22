// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#pragma once

#include <ftk/UI/IDialog.h>
#include <ftk/UI/ToolButton.h>

namespace djv
{
    namespace models
    {
        class SettingsModel;
    }

    namespace app
    {
        //! A tool button whose shortcut is set where it is: a right click
        //! opens a menu to assign a key or clear it, as Blender's buttons
        //! offer.
        class ShortcutToolButton : public ftk::ToolButton
        {
            FTK_NON_COPYABLE(ShortcutToolButton);

        protected:
            void _init(
                const std::shared_ptr<ftk::Context>&,
                const std::shared_ptr<ftk::Action>&,
                const std::shared_ptr<models::SettingsModel>&,
                const std::string& shortcutName,
                const std::shared_ptr<IWidget>& parent);

            ShortcutToolButton();

        public:
            virtual ~ShortcutToolButton();

            //! Create a button for an action, its shortcut stored under
            //! the given name ("<group>/<name>").
            static std::shared_ptr<ShortcutToolButton> create(
                const std::shared_ptr<ftk::Context>&,
                const std::shared_ptr<ftk::Action>&,
                const std::shared_ptr<models::SettingsModel>&,
                const std::string& shortcutName,
                const std::shared_ptr<IWidget>& parent = nullptr);

            void mousePressEvent(ftk::MouseClickEvent&) override;
            void mouseReleaseEvent(ftk::MouseClickEvent&) override;

        private:
            void _assign();
            void _clear();

            FTK_PRIVATE();
        };

        //! Waits for a key to bind to a shortcut. A key another shortcut
        //! has is refused, saying whose it is; the keys in use are listed
        //! under, to pick a free one.
        class ShortcutDialog : public ftk::IDialog
        {
            FTK_NON_COPYABLE(ShortcutDialog);

        protected:
            void _init(
                const std::shared_ptr<ftk::Context>&,
                const std::shared_ptr<models::SettingsModel>&,
                const std::string& shortcutName,
                const std::shared_ptr<IWidget>& parent);

            ShortcutDialog();

        public:
            virtual ~ShortcutDialog();

            static std::shared_ptr<ShortcutDialog> create(
                const std::shared_ptr<ftk::Context>&,
                const std::shared_ptr<models::SettingsModel>&,
                const std::string& shortcutName,
                const std::shared_ptr<IWidget>& parent = nullptr);

            std::shared_ptr<ftk::IWidget> getKeyFocus() const override;

        private:
            FTK_PRIVATE();
        };
    }
}
