// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#pragma once

#include <djv/UI/Export.h>
#include <djv/Models/SettingsModel.h>

#include <ftk/UI/IContainer.h>

#include <functional>

namespace tl
{
    class Player;
}

namespace djv
{
    namespace models
    {
        class ColorModel;
        class FilesModel;
        class TimeUnitsModel;
        class ViewportModel;
    }

    namespace ui
    {
        //! Where an export has got to.
        struct ExportProgress
        {
            bool active = false;
            //! Whether it ended with every frame written.
            bool finished = false;
            int64_t written = 0;
            int64_t total = 0;
            std::string fileName;
        };

        //! Export widget.
        class DJV_UI_API_TYPE ExportWidget : public ftk::IContainer
        {
            FTK_NON_COPYABLE(ExportWidget);

        protected:
            void _init(
                const std::shared_ptr<ftk::Context>&,
                const std::shared_ptr<models::FilesModel>&,
                const std::shared_ptr<models::ColorModel>&,
                const std::shared_ptr<models::ViewportModel>&,
                const std::shared_ptr<models::SettingsModel>&,
                const std::shared_ptr<models::TimeUnitsModel>&,
                const std::shared_ptr<IWidget>& parent);

            ExportWidget();

        public:
            DJV_UI_API virtual ~ExportWidget();

            DJV_UI_API static std::shared_ptr<ExportWidget> create(
                const std::shared_ptr<ftk::Context>&,
                const std::shared_ptr<models::FilesModel>&,
                const std::shared_ptr<models::ColorModel>&,
                const std::shared_ptr<models::ViewportModel>&,
                const std::shared_ptr<models::SettingsModel>&,
                const std::shared_ptr<models::TimeUnitsModel>&,
                const std::shared_ptr<IWidget>& parent = nullptr);

            //! Set the player.
            DJV_UI_API void setPlayer(const std::shared_ptr<tl::Player>&);

            //! Export a movie with the current settings, as the Export Movie
            //! button does. An existing file is written over only when asked
            //! to: there is no one to answer the question a script would
            //! otherwise be asked. The callback is called once with whether
            //! the movie was written, including when it could not start.
            DJV_UI_API void exportMovie(
                bool overwrite,
                const std::function<void(bool)>&);

            //! Where an export has got to, for a progress bar outside the
            //! tool: it runs in the background, and the tool may be closed.
            //! Called as frames are written and once more when it ends,
            //! with active false and whether it worked.
            DJV_UI_API void setProgressCallback(
                const std::function<void(const ExportProgress&)>&);

            //! Stop the export that is running, leaving what was written.
            DJV_UI_API void cancelExport();

            //! Make the window's OpenGL context current: the export draws
            //! in it between the window's own draws, and another window may
            //! have been drawn last.
            DJV_UI_API void setMakeCurrent(const std::function<void()>&);

        private:
            std::vector<ftk::ImageInfo> _getInfos() const;
            ftk::Size2I _getDefaultSize() const;
            ftk::Size2I _getWidthSize(int width, bool even) const;
            ftk::Size2I _getExportSize(const models::ExportSettings&) const;
            void _sizeUpdate();
            void _widgetUpdate(const models::ExportSettings&);
            OTIO_NS::TimeRange _getExportRange(models::ExportFileType) const;
            void _error(const std::string&);
            void _export(models::ExportFileType);
            void _exportStart(models::ExportFileType);
            void _exportTick();
            void _exportEnd(bool finished, const std::string& error);
            void _progress(bool active, bool finished);

            FTK_PRIVATE();
        };
    }
}
