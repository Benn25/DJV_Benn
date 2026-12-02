// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#include <djv/App/StatusBar.h>

#include <djv/App/App.h>
#include <djv/Models/FilesModel.h>
#include <djv/App/SystemMemory.h>
#include <djv/UI/ExportWidget.h>
#include <djv/Models/SettingsModel.h>
#include <djv/Models/ToolsModel.h>

#include <ftk/UI/DrawUtil.h>
#include <ftk/UI/Label.h>
#include <ftk/UI/RowLayout.h>
#include <ftk/UI/SysLogModel.h>
#include <ftk/Core/Context.h>
#include <ftk/Core/Format.h>
#include <ftk/Core/String.h>
#include <ftk/Core/Timer.h>

namespace djv
{
    namespace app
    {
        namespace
        {
            //! A line of text in a color of its own, rather than one of the
            //! style's: an ftk label only takes those.
            class ColorLabel : public ftk::IWidget
            {
            protected:
                void _init(const std::shared_ptr<ftk::Context>& context)
                {
                    IWidget::_init(context, "djv::app::ColorLabel", nullptr);
                }

            public:
                static std::shared_ptr<ColorLabel> create(const std::shared_ptr<ftk::Context>& context)
                {
                    auto out = std::shared_ptr<ColorLabel>(new ColorLabel);
                    out->_init(context);
                    return out;
                }

                const std::string& getText() const { return _text; }

                void setText(const std::string& value)
                {
                    if (value == _text)
                        return;
                    _text = value;
                    setSizeUpdate();
                    setDrawUpdate();
                }

                void setColor(const ftk::Color4F& value)
                {
                    _color = value;
                    setDrawUpdate();
                }

                ftk::Size2I getSizeHint() const override { return _sizeHint; }

                void sizeHintEvent(const ftk::SizeHintEvent& event) override
                {
                    IWidget::sizeHintEvent(event);
                    const float s = event.displayScale;
                    _marginX = event.style->getSizeRole(ftk::SizeRole::MarginSmall, s);
                    _marginY = event.style->getSizeRole(ftk::SizeRole::MarginInside, s);
                    _fontInfo = event.style->getFont(ftk::FontType::Regular, s);
                    _fontMetrics = event.fontSystem->getMetrics(_fontInfo);
                    const ftk::Size2I textSize = event.fontSystem->getSize(_text, _fontInfo);
                    _sizeHint = ftk::Size2I(
                        textSize.w + _marginX * 2,
                        _fontMetrics.lineHeight + _marginY * 2);
                }

                void drawEvent(const ftk::Box2I& drawRect, const ftk::DrawEvent& event) override
                {
                    IWidget::drawEvent(drawRect, event);
                    const ftk::Box2I& g = getGeometry();
                    event.render->drawText(
                        event.fontSystem->getGlyphs(_text, _fontInfo),
                        _fontMetrics,
                        ftk::V2I(
                            g.min.x + _marginX,
                            g.min.y + g.h() / 2 - _fontMetrics.lineHeight / 2),
                        _color);
                }

            private:
                std::string _text;
                ftk::Color4F _color;
                int _marginX = 0;
                int _marginY = 0;
                ftk::FontInfo _fontInfo;
                ftk::FontMetrics _fontMetrics;
                ftk::Size2I _sizeHint;
            };
        }

        namespace
        {
            //! An export running in the background: what is written, a thin
            //! bar in the accent color that fills as it goes, and a cross
            //! that cancels it, as Blender's status bar has for a render.
            class ExportBar : public ftk::IWidget
            {
            protected:
                void _init(const std::shared_ptr<ftk::Context>& context)
                {
                    IWidget::_init(context, "djv::app::ExportBar", nullptr);
                }

            public:
                static std::shared_ptr<ExportBar> create(const std::shared_ptr<ftk::Context>& context)
                {
                    auto out = std::shared_ptr<ExportBar>(new ExportBar);
                    out->_init(context);
                    return out;
                }

                void setProgress(const ui::ExportProgress& value)
                {
                    const std::string text = ftk::Format("Exporting {0}  {1} / {2}").
                        arg(ftk::elide(value.fileName, 32)).
                        arg(value.written).
                        arg(value.total).str();
                    const float fraction = value.total > 0 ?
                        std::clamp(static_cast<float>(value.written) / value.total, 0.F, 1.F) :
                        0.F;
                    if (text != _text)
                    {
                        _text = text;
                        setSizeUpdate();
                    }
                    _fraction = fraction;
                    setDrawUpdate();
                }

                //! The cross that cancels, in the status bar's coordinates.
                ftk::Box2I getCancelBox() const
                {
                    const ftk::Box2I& g = getGeometry();
                    return ftk::Box2I(g.max.x + 1 - _cancel, g.min.y, _cancel, g.h());
                }

                ftk::Size2I getSizeHint() const override { return _sizeHint; }

                void sizeHintEvent(const ftk::SizeHintEvent& event) override
                {
                    IWidget::sizeHintEvent(event);
                    const float s = event.displayScale;
                    _margin = event.style->getSizeRole(ftk::SizeRole::MarginSmall, s);
                    _marginY = event.style->getSizeRole(ftk::SizeRole::MarginInside, s);
                    _fontInfo = event.style->getFont(ftk::FontType::Regular, s);
                    _fontMetrics = event.fontSystem->getMetrics(_fontInfo);
                    _textW = event.fontSystem->getSize(_text, _fontInfo).w;
                    _bar = static_cast<int>(120 * s);
                    _cancel = _fontMetrics.lineHeight + _marginY * 2;
                    _sizeHint = ftk::Size2I(
                        _margin + _textW + _margin * 2 + _bar + _margin + _cancel,
                        _fontMetrics.lineHeight + _marginY * 2);
                    _scale = s;
                }

                void drawEvent(const ftk::Box2I& drawRect, const ftk::DrawEvent& event) override
                {
                    IWidget::drawEvent(drawRect, event);
                    const ftk::Box2I& g = getGeometry();
                    const ftk::Color4F text = event.style->getColorRole(ftk::ColorRole::Text);
                    event.render->drawText(
                        event.fontSystem->getGlyphs(_text, _fontInfo),
                        _fontMetrics,
                        ftk::V2I(
                            g.min.x + _margin,
                            g.min.y + g.h() / 2 - _fontMetrics.lineHeight / 2),
                        text);

                    // The bar, thin and centered on the line.
                    const int barH = std::max(3, static_cast<int>(5 * _scale));
                    const ftk::Box2I bar(
                        g.min.x + _margin + _textW + _margin * 2,
                        g.min.y + g.h() / 2 - barH / 2,
                        _bar,
                        barH);
                    event.render->drawRect(bar, event.style->getColorRole(ftk::ColorRole::Base));
                    const int fill = static_cast<int>(bar.w() * _fraction);
                    if (fill > 0)
                    {
                        event.render->drawRect(
                            ftk::Box2I(bar.min.x, bar.min.y, fill, bar.h()),
                            event.style->getColorRole(ftk::ColorRole::Checked));
                    }

                    // The cross.
                    const ftk::Box2I c = getCancelBox();
                    const float r = _fontMetrics.lineHeight * .22F;
                    const float cx = c.min.x + c.w() / 2.F;
                    const float cy = c.min.y + c.h() / 2.F;
                    ftk::LineOptions options;
                    options.width = std::max(1.F, 1.5F * _scale);
                    event.render->drawLines(
                        {
                            { ftk::V2F(cx - r, cy - r), ftk::V2F(cx + r, cy + r) },
                            { ftk::V2F(cx - r, cy + r), ftk::V2F(cx + r, cy - r) }
                        },
                        text,
                        options);
                }

            private:
                std::string _text;
                float _fraction = 0.F;
                int _margin = 0;
                int _marginY = 0;
                int _textW = 0;
                int _bar = 0;
                int _cancel = 0;
                float _scale = 1.F;
                ftk::FontInfo _fontInfo;
                ftk::FontMetrics _fontMetrics;
                ftk::Size2I _sizeHint;
            };
        }

        struct StatusBar::Private
        {
            std::weak_ptr<App> app;

            std::shared_ptr<ftk::Label> messagesLabel;
            std::shared_ptr<ftk::Label> infoLabel;
            std::shared_ptr<ColorLabel> lowMemoryLabel;
            std::shared_ptr<ftk::Label> memoryLabel;
            std::shared_ptr<ExportBar> exportBar;
            std::shared_ptr<ftk::Observer<ui::ExportProgress> > exportProgressObserver;
            std::string message;
            std::string hint;
            std::shared_ptr<ftk::HorizontalLayout> layout;
            std::string hoverTool;
            int cornerRadius = 0;

            std::shared_ptr<ftk::Timer> messagesTimer;
            std::shared_ptr<ftk::Timer> memoryTimer;

            std::shared_ptr<tl::Player> player;

            std::shared_ptr<ftk::ListObserver<ftk::LogItem> > messagesObserver;
            std::shared_ptr<ftk::Observer<std::shared_ptr<tl::Player> > > playerObserver;
            std::shared_ptr<ftk::Observer<std::string> > reportObserver;
            std::shared_ptr<ftk::Observer<bool> > lowMemoryObserver;
            std::shared_ptr<ftk::Observer<std::string> > mediaReferenceKeyObserver;
            std::shared_ptr<ftk::Observer<int> > videoLayerObserver;
        };

        void StatusBar::_init(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<App>& app,
            const std::shared_ptr<IWidget>& parent)
        {
            IMouseWidget::_init(
                context,
                "djv::app::StatusBar",
                parent);
            FTK_P();

            setHStretch(ftk::Stretch::Expanding);
            _setMouseHoverEnabled(true);
            _setMousePressEnabled(true);

            p.app = app;

            p.messagesLabel = ftk::Label::create(context);
            p.messagesLabel->setMarginRole(ftk::SizeRole::MarginSmall, ftk::SizeRole::MarginInside);
            p.messagesLabel->setHStretch(ftk::Stretch::Expanding);
            p.messagesLabel->setClipText(true);
            p.messagesLabel->setTooltip(
                "Display messages.\n"
                "\n"
                "Click to open messages tool.");

            p.infoLabel = ftk::Label::create(context);
            p.infoLabel->setMarginRole(ftk::SizeRole::MarginSmall, ftk::SizeRole::MarginInside);
            p.infoLabel->setClipText(true);

            // Memory in use, as Blender's status bar has it: what this
            // process holds, the system's use of its total, and the video
            // memory.
            p.lowMemoryLabel = ColorLabel::create(context);
            p.lowMemoryLabel->setColor(App::getLowMemoryColor());
            p.lowMemoryLabel->setVisible(false);

            p.memoryLabel = ftk::Label::create(context);
            p.memoryLabel->setMarginRole(ftk::SizeRole::MarginSmall, ftk::SizeRole::MarginInside);
            p.memoryLabel->setTooltip(
                "RAM: the memory DJV uses (the system's use of its total).\n"
                "VRAM: the video memory DJV uses, of the graphics card's total.\n"
                "\n"
                "Click to keep the memory low: the cache at a fifth of its size\n"
                "in the settings, until clicked again.");

            p.exportBar = ExportBar::create(context);
            p.exportBar->setVisible(false);

            p.layout = ftk::HorizontalLayout::create(context, shared_from_this());
            p.layout->setSpacingRole(ftk::SizeRole::SpacingTool);
            p.messagesLabel->setParent(p.layout);
            p.exportBar->setParent(p.layout);
            p.infoLabel->setParent(p.layout);
            p.lowMemoryLabel->setParent(p.layout);
            p.memoryLabel->setParent(p.layout);

            p.messagesTimer = ftk::Timer::create(context);

            p.memoryTimer = ftk::Timer::create(context);
            p.memoryTimer->setRepeating(true);
            _memoryUpdate();
            p.memoryTimer->start(
                std::chrono::seconds(1),
                [this]
                {
                    _memoryUpdate();
                });

            p.messagesObserver = ftk::ListObserver<ftk::LogItem>::create(
                app->getSysLogModel()->observeMessages(),
                [this](const std::vector<ftk::LogItem>& value)
                {
                    FTK_P();
                    std::string text;
                    if (!value.empty())
                    {
                        // The message alone: it has just appeared, so the time
                        // it appeared at says nothing. The messages tool has
                        // the timestamps.
                        text = ftk::getLabel(value.back(), ftk::LogLabel::Message);
                    }
                    p.message = text;
                    _messagesUpdate();
                    if (!value.empty())
                    {
                        p.messagesTimer->start(
                            std::chrono::seconds(5),
                            [this]
                            {
                                _p->message = std::string();
                                _messagesUpdate();
                            });
                    }
                });

            p.lowMemoryObserver = ftk::Observer<bool>::create(
                app->observeLowMemory(),
                [this](bool)
                {
                    _memoryUpdate();
                });

            p.exportProgressObserver = ftk::Observer<ui::ExportProgress>::create(
                app->observeExportProgress(),
                [this](const ui::ExportProgress& value)
                {
                    FTK_P();
                    p.exportBar->setProgress(value);
                    p.exportBar->setVisible(value.active);
                    p.exportBar->setTooltip(value.active ?
                        "An export running in the background.\n\nClick the cross to cancel it." :
                        std::string());
                });

            // A report shows where the messages do, for as long.
            p.reportObserver = ftk::Observer<std::string>::create(
                app->observeReport(),
                [this](const std::string& value)
                {
                    FTK_P();
                    if (value.empty())
                        return;
                    p.message = value;
                    _messagesUpdate();
                    // Long, unlike a message: it is where a render has got
                    // to, and stays until something else is said.
                    p.messagesTimer->start(
                        std::chrono::minutes(2),
                        [this]
                        {
                            _p->message = std::string();
                            _messagesUpdate();
                        });
                });

            p.playerObserver = ftk::Observer<std::shared_ptr<tl::Player> >::create(
                app->observePlayer(),
                [this](const std::shared_ptr<tl::Player>& player)
                {
                    FTK_P();
                    p.player = player;
                    p.mediaReferenceKeyObserver.reset();
                    p.videoLayerObserver.reset();
                    if (player)
                    {
                        // The information describes the media reference being
                        // read, so it is refreshed when the key changes. The
                        // observer also reports the current key, which covers
                        // the new player.
                        p.mediaReferenceKeyObserver = ftk::Observer<std::string>::create(
                            player->observeMediaReferenceKey(),
                            [this](const std::string&)
                            {
                                FTK_P();
                                _infoUpdate(
                                    p.player->getPath(),
                                    p.player->getIOInfo(),
                                    p.player->getVideoLayer());
                            });

                        // And on the layer: what is reported is the layer
                        // being shown, and a file can hold layers of
                        // different types.
                        p.videoLayerObserver = ftk::Observer<int>::create(
                            player->observeVideoLayer(),
                            [this](int value)
                            {
                                FTK_P();
                                _infoUpdate(
                                    p.player->getPath(),
                                    p.player->getIOInfo(),
                                    value);
                            });
                    }
                    else
                    {
                        _infoUpdate(ftk::Path(), tl::IOInfo(), 0);
                    }
                });
        }

        StatusBar::StatusBar() :
            _p(new Private)
        {}

        StatusBar::~StatusBar()
        {}

        std::shared_ptr<StatusBar> StatusBar::create(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<App>& app,
            const std::shared_ptr<IWidget>& parent)
        {
            auto out = std::shared_ptr<StatusBar>(new StatusBar);
            out->_init(context, app, parent);
            return out;
        }

            void StatusBar::setHint(const std::string& value)
        {
            FTK_P();
            if (value == p.hint)
                return;
            p.hint = value;
            _messagesUpdate();
        }

        void StatusBar::_memoryUpdate()
        {
            FTK_P();
            // Kept low, it says so first, in its color, with the cache size
            // in use.
            bool lowMemory = false;
            if (auto app = p.app.lock())
            {
                lowMemory = app->isLowMemory();
                if (lowMemory)
                {
                    p.lowMemoryLabel->setText(ftk::Format("Low memory, cache {0} GB").
                        arg(app->getCacheOptions().videoGB, 1).str());
                }
            }
            p.lowMemoryLabel->setVisible(lowMemory);
            p.memoryLabel->setText(getSystemMemoryLabel(getSystemMemory()));
        }

        void StatusBar::_messagesUpdate()
        {
            FTK_P();
            const std::string& text = !p.hint.empty() ? p.hint : p.message;
            // The first line only: the bar is one line tall, and a message
            // of several made it grow and the whole window resize with it.
            // The tooltip keeps all of it.
            p.messagesLabel->setText(text.substr(0, text.find_first_of("\r\n")));
            p.messagesLabel->setTooltip(text);
        }

    ftk::Size2I StatusBar::getSizeHint() const
        {
            return _p->layout->getSizeHint();
        }

        void StatusBar::setGeometry(const ftk::Box2I & value)
        {
            IMouseWidget::setGeometry(value);
            _p->layout->setGeometry(value);
        }

        void StatusBar::sizeHintEvent(const ftk::SizeHintEvent& event)
        {
            IMouseWidget::sizeHintEvent(event);
            _p->cornerRadius = event.style->getSizeRole(
                ftk::SizeRole::CornerRadius,
                event.displayScale);
        }

        void StatusBar::drawEvent(
            const ftk::Box2I& drawRect,
            const ftk::DrawEvent& event)
        {
            IMouseWidget::drawEvent(drawRect, event);
            FTK_P();
            // The message and the file information open their tools, so
            // they light up like flat buttons: nothing else in the bar says
            // they can be clicked.
            if (!p.hoverTool.empty())
            {
                event.render->drawMesh(
                    ftk::rect(_getToolBox(p.hoverTool), p.cornerRadius),
                    event.style->getColorRole(_isMousePressed() ?
                        ftk::ColorRole::Pressed :
                        ftk::ColorRole::Hover));
            }
        }

        void StatusBar::mouseLeaveEvent()
        {
            IMouseWidget::mouseLeaveEvent();
            FTK_P();
            if (!p.hoverTool.empty())
            {
                p.hoverTool = std::string();
                setDrawUpdate();
            }
        }

        void StatusBar::mouseMoveEvent(ftk::MouseMoveEvent& event)
        {
            IMouseWidget::mouseMoveEvent(event);
            FTK_P();
            const std::string tool = _getTool(event.pos);
            if (tool != p.hoverTool)
            {
                p.hoverTool = tool;
                setDrawUpdate();
            }
        }

        void StatusBar::mousePressEvent(ftk::MouseClickEvent& event)
        {
            IMouseWidget::mousePressEvent(event);
            event.accept = true;
            setDrawUpdate();
        }

        void StatusBar::mouseReleaseEvent(ftk::MouseClickEvent& event)
        {
            IMouseWidget::mouseReleaseEvent(event);
            FTK_P();
            event.accept = true;
            setDrawUpdate();
            // A cancelled press (a touch gesture took it) opens nothing.
            const std::string tool = event.cancel ? std::string() : _getTool(event.pos);
            if ("Memory" == tool)
            {
                if (auto app = p.app.lock())
                {
                    app->setLowMemory(!app->isLowMemory());
                }
            }
            else if ("Export" == tool)
            {
                if (auto app = p.app.lock())
                {
                    app->cancelExport();
                }
            }
            else if (!tool.empty())
            {
                if (auto app = p.app.lock())
                {
                    auto toolsModel = app->getToolsModel();
                    const bool open = !toolsModel->isToolOpen(tool);
                    toolsModel->setToolOpen(tool, open);
                    if (open)
                    {
                        // See the note in ToolsActions: a tool opened while
                        // the panel is hidden has to bring it back.
                        auto window = app->getSettingsModel()->getWindow();
                        if (!window.tools)
                        {
                            window.tools = true;
                            app->getSettingsModel()->setWindow(window);
                        }
                    }
                }
            }
        }

        void StatusBar::_infoUpdate(
            const ftk::Path& path,
            const tl::IOInfo& info,
            int videoLayer)
        {
            FTK_P();
            const std::string tooltipFormat =
                "{0}\n"
                "\n"
                "Click to open the information tool.";
            const std::string tooltipDefault =
                "Display information about the current file.";

            std::vector<std::string> s;
            s.push_back(ftk::elide(models::getDisplayName(path)));
            if (!info.video.empty())
            {
                s.push_back(std::string(
                    ftk::Format("V: {0}").
                    arg(ftk::getLabel(tl::getVideoInfo(info, videoLayer)))));
            }
            if (info.audio.isValid())
            {
                s.push_back(std::string(
                    ftk::Format("A: {0}").
                    arg(tl::getLabel(info.audio, true))));
            }
            p.infoLabel->setText(ftk::join(s, ", "));

            s.clear();
            s.push_back(path.get());
            if (!info.video.empty())
            {
                s.push_back(std::string(
                    ftk::Format("Video: {0}").
                    arg(ftk::getLabel(tl::getVideoInfo(info, videoLayer)))));
            }
            if (info.audio.isValid())
            {
                s.push_back(std::string(
                    ftk::Format("Audio: {0}").
                    arg(tl::getLabel(info.audio))));
            }
            const std::string tooltip = ftk::join(s, "\n");
            p.infoLabel->setTooltip(ftk::Format(tooltipFormat).
                arg(!tooltip.empty() ? tooltip : tooltipDefault));
        }


        std::string StatusBar::_getTool(const ftk::V2I& pos) const
        {
            std::string out;
            for (const std::string& tool : { "Export", "Messages", "Information", "Memory" })
            {
                const ftk::Box2I box = _getToolBox(tool);
                if (box.isValid() && ftk::contains(box, pos))
                {
                    out = tool;
                    break;
                }
            }
            return out;
        }

        ftk::Box2I StatusBar::_getToolBox(const std::string& tool) const
        {
            // Only the text: the message label stretches across the bar,
            // and an empty stretch of it is not something to click.
            FTK_P();
            ftk::Box2I out;
            if ("Export" == tool)
            {
                if (p.exportBar->isVisible(false))
                {
                    out = p.exportBar->getCancelBox();
                }
                return out;
            }
            const auto& label =
                "Messages" == tool ? p.messagesLabel :
                "Memory" == tool ? p.memoryLabel :
                p.infoLabel;
            if (!label->getText().empty())
            {
                const ftk::Box2I& g = label->getGeometry();
                const ftk::Size2I hint = label->getSizeHint();
                const int w = std::min(hint.w, g.w());
                out = ftk::Box2I(
                    ftk::HAlign::Right == label->getHAlign() ? g.max.x + 1 - w : g.min.x,
                    g.min.y,
                    w,
                    g.h());
            }
            // The memory with what says it is kept low, as one.
            if ("Memory" == tool && out.isValid() && p.lowMemoryLabel->isVisible(false))
            {
                const ftk::Box2I& g = p.lowMemoryLabel->getGeometry();
                out = ftk::Box2I(
                    ftk::V2I(std::min(g.min.x, out.min.x), std::min(g.min.y, out.min.y)),
                    ftk::V2I(std::max(g.max.x, out.max.x), std::max(g.max.y, out.max.y)));
            }
            return out;
        }
    }
}
