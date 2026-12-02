// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#include <djv/App/ExportTool.h>

#include <djv/App/App.h>
#include <djv/App/MainWindow.h>
#include <djv/UI/Viewport.h>
#include <djv/UI/ExportWidget.h>

#include <tlRender/Timeline/Player.h>

#include <ftk/Core/Format.h>

namespace djv
{
    namespace app
    {
        struct ExportTool::Private
        {
            std::shared_ptr<ui::ExportWidget> widget;

            std::shared_ptr<ftk::Observer<std::shared_ptr<tl::Player> > > playerObserver;
        };

        void ExportTool::_init(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<App>& app,
            const std::shared_ptr<MainWindow>& mainWindow,
            const std::shared_ptr<IWidget>& parent)
        {
            IToolWidget::_init(
                context,
                app,
                mainWindow,
                "Export",
                "Export",
                "djv::app::ExportTool",
                parent);
            FTK_P();

            p.widget = ui::ExportWidget::create(
                context,
                app->getFilesModel(),
                app->getColorModel(),
                app->getViewportModel(),
                app->getSettingsModel(),
                app->getTimeUnitsModel());

            _setWidget(p.widget);

            // The export runs in the background: drawn in the main window's
            // context, and followed in the status bar, which also cancels it.
            std::weak_ptr<App> appWeak(app);
            std::weak_ptr<MainWindow> mainWindowWeak(mainWindow);
            p.widget->setMakeCurrent(
                [mainWindowWeak]
                {
                    if (auto mainWindow = mainWindowWeak.lock())
                    {
                        mainWindow->makeGLCurrent();
                    }
                });
            p.widget->setProgressCallback(
                [appWeak, mainWindowWeak](const ui::ExportProgress& value)
                {
                    if (auto app = appWeak.lock())
                    {
                        app->setExportProgress(value);
                        if (!value.active)
                        {
                            const std::string text = value.finished ?
                                ftk::Format("Exported {0}").arg(value.fileName).str() :
                                ftk::Format("Export stopped: {0} of {1} frames written").
                                    arg(value.written).arg(value.total).str();
                            app->report(text);
                            if (auto mainWindow = mainWindowWeak.lock())
                            {
                                mainWindow->getViewport()->showReport(
                                    text,
                                    value.finished ?
                                        ftk::Color4F(.3F, .85F, .35F) :
                                        ftk::Color4F(1.F, .6F, .2F));
                            }
                        }
                    }
                });
            std::weak_ptr<ui::ExportWidget> widgetWeak(p.widget);
            app->setExportCancel(
                [widgetWeak]
                {
                    if (auto widget = widgetWeak.lock())
                    {
                        widget->cancelExport();
                    }
                });

            p.playerObserver = ftk::Observer<std::shared_ptr<tl::Player> >::create(
                app->observePlayer(),
                [this](const std::shared_ptr<tl::Player>& value)
                {
                    _p->widget->setPlayer(value);
                });
        }

        ExportTool::ExportTool() :
            _p(new Private)
        {}

        ExportTool::~ExportTool()
        {}

        void ExportTool::exportMovie(
            bool overwrite,
            const std::function<void(bool)>& callback)
        {
            _p->widget->exportMovie(overwrite, callback);
        }

        std::shared_ptr<ExportTool> ExportTool::create(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<App>& app,
            const std::shared_ptr<MainWindow>& mainWindow,
            const std::shared_ptr<IWidget>& parent)
        {
            auto out = std::shared_ptr<ExportTool>(new ExportTool);
            out->_init(context, app, mainWindow, parent);
            return out;
        }
    }
}
