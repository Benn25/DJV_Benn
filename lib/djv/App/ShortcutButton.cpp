// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#include <djv/App/ShortcutButton.h>

#include <djv/Models/SettingsModel.h>

#include <ftk/UI/Divider.h>
#include <ftk/UI/IWindow.h>
#include <ftk/UI/Label.h>
#include <ftk/UI/Menu.h>
#include <ftk/UI/PushButton.h>
#include <ftk/UI/RowLayout.h>
#include <ftk/UI/ScrollWidget.h>
#include <ftk/UI/Spacer.h>
#include <ftk/Core/Format.h>

#include <algorithm>

namespace djv
{
    namespace app
    {
        namespace
        {
            //! The text a shortcut is listed under.
            std::string getShortcutText(
                const std::shared_ptr<models::SettingsModel>& settings,
                const std::string& name)
            {
                for (const auto& i : settings->getShortcuts().shortcuts)
                {
                    if (i.name == name)
                    {
                        return !i.text.empty() ? i.text : name;
                    }
                }
                return name;
            }
        }

        struct ShortcutToolButton::Private
        {
            std::shared_ptr<models::SettingsModel> settings;
            std::string shortcutName;
            bool rightPress = false;
            std::shared_ptr<ftk::Menu> menu;
            std::shared_ptr<ShortcutDialog> dialog;
        };

        void ShortcutToolButton::_init(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<ftk::Action>& action,
            const std::shared_ptr<models::SettingsModel>& settings,
            const std::string& shortcutName,
            const std::shared_ptr<IWidget>& parent)
        {
            ftk::ToolButton::_init(context, action, parent);
            FTK_P();
            p.settings = settings;
            p.shortcutName = shortcutName;
        }

        ShortcutToolButton::ShortcutToolButton() :
            _p(new Private)
        {}

        ShortcutToolButton::~ShortcutToolButton()
        {}

        std::shared_ptr<ShortcutToolButton> ShortcutToolButton::create(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<ftk::Action>& action,
            const std::shared_ptr<models::SettingsModel>& settings,
            const std::string& shortcutName,
            const std::shared_ptr<IWidget>& parent)
        {
            auto out = std::shared_ptr<ShortcutToolButton>(new ShortcutToolButton);
            out->_init(context, action, settings, shortcutName, parent);
            return out;
        }

        void ShortcutToolButton::mousePressEvent(ftk::MouseClickEvent& event)
        {
            FTK_P();
            if (ftk::MouseButton::Right == event.button)
            {
                event.accept = true;
                p.rightPress = true;
                return;
            }
            ftk::ToolButton::mousePressEvent(event);
        }

        void ShortcutToolButton::mouseReleaseEvent(ftk::MouseClickEvent& event)
        {
            FTK_P();
            if (p.rightPress)
            {
                p.rightPress = false;
                event.accept = true;
                if (event.cancel)
                    return;
                auto context = getContext();
                auto window = getWindow();
                if (!context || !window)
                    return;

                // Whether there is a key to clear.
                bool bound = false;
                for (const auto& i : p.settings->getShortcuts().shortcuts)
                {
                    if (i.name == p.shortcutName)
                    {
                        bound =
                            i.primary.key != ftk::Key::Unknown ||
                            i.secondary.key != ftk::Key::Unknown;
                        break;
                    }
                }
                std::weak_ptr<ShortcutToolButton> weak =
                    std::dynamic_pointer_cast<ShortcutToolButton>(shared_from_this());
                p.menu = ftk::Menu::create(context);
                p.menu->addAction(ftk::Action::create(
                    "Assign Shortcut...",
                    [weak]
                    {
                        if (auto button = weak.lock())
                        {
                            button->_assign();
                        }
                    }));
                auto clear = ftk::Action::create(
                    "Clear Shortcut",
                    [weak]
                    {
                        if (auto button = weak.lock())
                        {
                            button->_clear();
                        }
                    });
                p.menu->addAction(clear);
                p.menu->setEnabled(clear, bound);
                p.menu->open(window, getGeometry());
                return;
            }
            ftk::ToolButton::mouseReleaseEvent(event);
        }

        void ShortcutToolButton::_assign()
        {
            FTK_P();
            auto context = getContext();
            auto window = getWindow();
            if (!context || !window)
                return;
            p.dialog = ShortcutDialog::create(context, p.settings, p.shortcutName);
            p.dialog->open(window);
            std::weak_ptr<ShortcutToolButton> weak =
                std::dynamic_pointer_cast<ShortcutToolButton>(shared_from_this());
            p.dialog->setCloseCallback(
                [weak]
                {
                    if (auto button = weak.lock())
                    {
                        button->_p->dialog.reset();
                    }
                });
        }

        void ShortcutToolButton::_clear()
        {
            FTK_P();
            auto settings = p.settings->getShortcuts();
            for (auto& i : settings.shortcuts)
            {
                if (i.name == p.shortcutName)
                {
                    i.primary = ftk::KeyShortcut();
                    i.secondary = ftk::KeyShortcut();
                }
            }
            p.settings->setShortcuts(settings);
        }

        namespace
        {
            //! The dialog's contents, which take the key pressed.
            class KeyCatcher : public ftk::IMouseWidget
            {
            protected:
                void _init(
                    const std::shared_ptr<ftk::Context>& context,
                    const std::shared_ptr<models::SettingsModel>& settings,
                    const std::string& shortcutName,
                    const std::shared_ptr<IWidget>& parent)
                {
                    IMouseWidget::_init(context, "djv::app::KeyCatcher", parent);
                    setAcceptsKeyFocus(true);
                    _setMousePressEnabled(true);

                    _settings = settings;
                    _shortcutName = shortcutName;
                    _text = getShortcutText(settings, shortcutName);

                    // The keys in use, by key, to pick a free one.
                    std::vector<std::pair<std::string, std::string> > used;
                    for (const auto& i : settings->getShortcuts().shortcuts)
                    {
                        for (const auto& key : { i.primary, i.secondary })
                        {
                            if (key.key != ftk::Key::Unknown)
                            {
                                used.push_back({
                                    ftk::getShortcutLabel(key.key, key.modifiers),
                                    !i.text.empty() ? i.text : i.name });
                            }
                        }
                    }
                    std::sort(used.begin(), used.end());
                    std::string usedText;
                    for (const auto& i : used)
                    {
                        if (!usedText.empty())
                        {
                            usedText += "\n";
                        }
                        usedText += i.first + "    " + i.second;
                    }

                    _layout = ftk::VerticalLayout::create(context, shared_from_this());
                    _layout->setSpacingRole(ftk::SizeRole::None);
                    auto vLayout = ftk::VerticalLayout::create(context, _layout);
                    vLayout->setMarginRole(ftk::SizeRole::Margin);
                    vLayout->setSpacingRole(ftk::SizeRole::SpacingSmall);
                    auto label = ftk::Label::create(
                        context,
                        ftk::Format("Press the key for \"{0}\".").arg(_text).str(),
                        vLayout);
                    label->setAlign(ftk::HAlign::Left, ftk::VAlign::Center);
                    _message = ftk::Label::create(
                        context,
                        "Escape cancels.",
                        vLayout);
                    _message->setAlign(ftk::HAlign::Left, ftk::VAlign::Center);
                    auto usedLabel = ftk::Label::create(context, "Keys in use:", vLayout);
                    usedLabel->setAlign(ftk::HAlign::Left, ftk::VAlign::Center);
                    auto scroll = ftk::ScrollWidget::create(
                        context,
                        ftk::ScrollType::Vertical,
                        vLayout);
                    scroll->setBorder(true);
                    scroll->setVStretch(ftk::Stretch::Expanding);
                    auto list = ftk::Label::create(context, usedText);
                    list->setAlign(ftk::HAlign::Left, ftk::VAlign::Top);
                    list->setMarginRole(ftk::SizeRole::MarginSmall);
                    scroll->setWidget(list);
                    ftk::Divider::create(context, ftk::Orientation::Vertical, _layout);
                    auto hLayout = ftk::HorizontalLayout::create(context, _layout);
                    hLayout->setMarginRole(ftk::SizeRole::MarginSmall);
                    hLayout->setSpacingRole(ftk::SizeRole::SpacingSmall);
                    auto spacer = ftk::Spacer::create(context, ftk::Orientation::Horizontal, hLayout);
                    spacer->setSpacingRole(ftk::SizeRole::None);
                    spacer->setHStretch(ftk::Stretch::Expanding);
                    auto cancel = ftk::PushButton::create(context, "Cancel", hLayout);
                    cancel->setClickedCallback(
                        [this]
                        {
                            if (_closeCallback)
                            {
                                _closeCallback();
                            }
                        });
                }

                KeyCatcher() = default;

            public:
                static std::shared_ptr<KeyCatcher> create(
                    const std::shared_ptr<ftk::Context>& context,
                    const std::shared_ptr<models::SettingsModel>& settings,
                    const std::string& shortcutName,
                    const std::shared_ptr<IWidget>& parent)
                {
                    auto out = std::shared_ptr<KeyCatcher>(new KeyCatcher);
                    out->_init(context, settings, shortcutName, parent);
                    return out;
                }

                void setCloseCallback(const std::function<void(void)>& value)
                {
                    _closeCallback = value;
                }

                ftk::Size2I getSizeHint() const override
                {
                    return _layout->getSizeHint();
                }

                void setGeometry(const ftk::Box2I& value) override
                {
                    IMouseWidget::setGeometry(value);
                    _layout->setGeometry(value);
                }

                void mousePressEvent(ftk::MouseClickEvent& event) override
                {
                    IMouseWidget::mousePressEvent(event);
                    takeKeyFocus();
                }

                void keyPressEvent(ftk::KeyEvent& event) override
                {
                    switch (event.key)
                    {
                    // A modifier alone is the start of a shortcut; these
                    // are the way out, or no key at all.
                    case ftk::Key::Unknown:
                    case ftk::Key::CapsLock:
                    case ftk::Key::ScrollLock:
                    case ftk::Key::NumLock:
                        event.accept = true;
                        break;
                    case ftk::Key::Escape:
                        event.accept = true;
                        if (_closeCallback)
                        {
                            _closeCallback();
                        }
                        break;
                    default:
                    {
                        event.accept = true;
                        const ftk::KeyShortcut key(event.key, event.modifiers);
                        const std::string label = ftk::getShortcutLabel(key.key, key.modifiers);
                        auto settings = _settings->getShortcuts();
                        // Another shortcut's key is refused: one key, one
                        // thing.
                        for (const auto& i : settings.shortcuts)
                        {
                            if (i.name != _shortcutName &&
                                (i.primary == key || i.secondary == key))
                            {
                                _message->setText(ftk::Format(
                                    "{0} is already used by \"{1}\". Press another key.").
                                    arg(label).
                                    arg(!i.text.empty() ? i.text : i.name).str());
                                _message->setTextRole(ftk::ColorRole::Red);
                                return;
                            }
                        }
                        for (auto& i : settings.shortcuts)
                        {
                            if (i.name == _shortcutName)
                            {
                                i.primary = key;
                                if (i.secondary == key)
                                {
                                    i.secondary = ftk::KeyShortcut();
                                }
                            }
                        }
                        _settings->setShortcuts(settings);
                        if (_closeCallback)
                        {
                            _closeCallback();
                        }
                        break;
                    }
                    }
                }

                void keyReleaseEvent(ftk::KeyEvent& event) override
                {
                    event.accept = true;
                }

            private:
                std::shared_ptr<models::SettingsModel> _settings;
                std::string _shortcutName;
                std::string _text;
                std::shared_ptr<ftk::Label> _message;
                std::shared_ptr<ftk::VerticalLayout> _layout;
                std::function<void(void)> _closeCallback;
            };
        }

        struct ShortcutDialog::Private
        {
            std::shared_ptr<KeyCatcher> widget;
        };

        void ShortcutDialog::_init(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<models::SettingsModel>& settings,
            const std::string& shortcutName,
            const std::shared_ptr<IWidget>& parent)
        {
            IDialog::_init(context, "djv::app::ShortcutDialog", parent);
            FTK_P();
            setTitle("Assign Shortcut");
            p.widget = KeyCatcher::create(context, settings, shortcutName, shared_from_this());
            p.widget->setCloseCallback(
                [this]
                {
                    close();
                });
        }

        ShortcutDialog::ShortcutDialog() :
            _p(new Private)
        {}

        ShortcutDialog::~ShortcutDialog()
        {}

        std::shared_ptr<ShortcutDialog> ShortcutDialog::create(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<models::SettingsModel>& settings,
            const std::string& shortcutName,
            const std::shared_ptr<IWidget>& parent)
        {
            auto out = std::shared_ptr<ShortcutDialog>(new ShortcutDialog);
            out->_init(context, settings, shortcutName, parent);
            return out;
        }

        std::shared_ptr<ftk::IWidget> ShortcutDialog::getKeyFocus() const
        {
            return _p->widget;
        }
    }
}
