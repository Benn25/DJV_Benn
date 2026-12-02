// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#include <djv/UI/ExportWidget.h>
#include <djv/UI/FluidButtons.h>

#include <djv/UI/ExportWidgets.h>
#include <djv/Models/ColorModel.h>
#include <djv/Models/FilesModel.h>
#include <djv/Models/ViewportModel.h>

#include <tlRender/GL/Render.h>
#include <tlRender/UI/Viewport.h>
#include <tlRender/Timeline/CompareOptions.h>
#include <tlRender/Timeline/IRender.h>
#include <tlRender/Timeline/Util.h>
#include <tlRender/IO/System.h>
#if defined(TLRENDER_FFMPEG_PLUGIN)
#include <tlRender/IO/FFmpeg.h>
#endif // TLRENDER_FFMPEG_PLUGIN

#include <tlRender/Core/Audio.h>

#include <ftk/UI/ComboBox.h>
#include <ftk/UI/DialogSystem.h>
#include <ftk/UI/FileEdit.h>
#include <ftk/UI/FormLayout.h>
#include <ftk/UI/IntEdit.h>
#include <ftk/UI/Label.h>
#include <ftk/UI/RowLayout.h>
#include <ftk/UI/ScreenshotTag.h>
#include <ftk/UI/TabBar.h>
#include <ftk/UI/TabWidget.h>
#include <ftk/GL/Init.h>
#include <ftk/GL/GL.h>
#include <ftk/GL/OffscreenBuffer.h>
#include <ftk/GL/Util.h>
#include <ftk/Core/Format.h>
#include <ftk/Core/Timer.h>
#include <ftk/Core/Path.h>

#if defined(FTK_SDL3)
#include <SDL3/SDL.h>
#endif // FTK_SDL3

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>

namespace djv
{
    namespace ui
    {
        namespace
        {
            const int customSizeMin = 1;
            const int customSizeMax = 16384;

            // Scale a comparison layout to the export size. The boxes come
            // out of the comparison at the size it lays out to naturally; a
            // custom or preset export size stretches that, the same as the
            // single image case does. Scaling the edges rather than the
            // origin and the size keeps neighbouring boxes touching instead
            // of leaving a seam between them.
            std::vector<ftk::Box2I> scaleBoxes(
                const std::vector<ftk::Box2I>& boxes,
                const ftk::Size2I& from,
                const ftk::Size2I& to)
            {
                if (!from.isValid() || from == to)
                {
                    return boxes;
                }
                const double sx = to.w / static_cast<double>(from.w);
                const double sy = to.h / static_cast<double>(from.h);
                std::vector<ftk::Box2I> out;
                for (const auto& box : boxes)
                {
                    const int x0 = std::lround(box.min.x * sx);
                    const int y0 = std::lround(box.min.y * sy);
                    const int x1 = std::lround((box.max.x + 1) * sx);
                    const int y1 = std::lround((box.max.y + 1) * sy);
                    out.push_back(ftk::Box2I(x0, y0, x1 - x0, y1 - y0));
                }
                return out;
            }
        }

        struct ExportWidget::Private
        {
            std::shared_ptr<tl::Player> player;
            std::shared_ptr<models::SettingsModel> settings;
            std::weak_ptr<models::FilesModel> filesModel;
            std::weak_ptr<models::ColorModel> colorModel;
            std::weak_ptr<models::ViewportModel> viewportModel;

            struct ExportData
            {
                ~ExportData()
                {
                    // Stopped, not waited for: a cancel leaves what was
                    // written so far.
                    {
                        std::unique_lock<std::mutex> lock(mutex);
                        cancel = true;
                    }
                    cv.notify_all();
                    if (thread.joinable())
                    {
                        thread.join();
                    }
                }

                models::ExportFileType fileType = models::ExportFileType::Image;
                OTIO_NS::TimeRange range;
                int64_t frame = 0;
                ftk::Path path;
                ftk::ImageInfo info;
                std::shared_ptr<tl::IWrite> writer;
                bool hasAudio = false;
                double audioStartSeconds = 0.0;
                double audioDurationSeconds = 0.0;
                double audioSeconds = 0.0;
                int64_t audioSamples = 0;
                tl::OCIOOptions ocioOptions;
                tl::LUTOptions lutOptions;
                // One entry per video source: the A file followed by the
                // files it is being compared with. The layout is computed
                // once so that it cannot shift part way through a movie.
                std::vector<ftk::ImageOptions> imageOptions;
                std::vector<tl::DisplayOptions> displayOptions;
                tl::CompareOptions compareOptions;
                std::vector<ftk::Box2I> boxes;
                //! What the picture is rendered into on the way to the file.
                //!
                //! Not the viewport's buffer, which is a choice about
                //! showing: a viewport trades precision for memory because
                //! several buffers are live at once and a display has
                //! nowhere to put the difference. An export renders one
                //! frame at a time into a file that may well be asked to
                //! hold it, so it takes the most this build has.
                ftk::ImageType colorBuffer = tl::ui::getViewportColorBufferDefault();
                std::shared_ptr<ftk::gl::OffscreenBuffer> buffer;
                std::shared_ptr<tl::IRender> render;

                //! What is exported, taken when it starts: it runs in the
                //! background, and another file may be opened meanwhile.
                std::shared_ptr<tl::Timeline> timeline;
                std::vector<std::shared_ptr<tl::Timeline> > compare;
                std::vector<int> compareVideoLayers;
                int videoLayer = 0;
                OTIO_NS::TimeRange timeRange;
                tl::CompareTime compareTime = tl::CompareTime::Relative;
                tl::IOOptions readOptions;
                double speed = 24.0;

                //! The frames asked for ahead of the one being rendered, so
                //! the files are read in parallel and the window does not
                //! wait on them: a frame is rendered once all of its sources
                //! have arrived.
                struct Pending
                {
                    int64_t frame = 0;
                    std::vector<tl::VideoRequest> requests;
                };
                std::deque<Pending> pending;
                int64_t requestFrame = 0;

                //! The writer, on a thread of its own at a low priority:
                //! encoding is most of the work. The rendered images wait
                //! for it in a short queue, which holds the rendering back
                //! rather than filling the memory.
                std::thread thread;
                std::mutex mutex;
                std::condition_variable cv;
                std::deque<std::pair<OTIO_NS::RationalTime, std::shared_ptr<ftk::Image> > > queue;
                bool rendered = false;
                bool cancel = false;
                std::string error;
                std::atomic<int64_t> written{ 0 };
                std::atomic<bool> done{ false };
            };
            std::unique_ptr<ExportData> exportData;

            std::shared_ptr<ftk::FileEdit> dirEdit;
            std::shared_ptr<ftk::ComboBox> renderSizeComboBox;
            std::shared_ptr<ftk::Label> sizeLabel;
            std::shared_ptr<ftk::IntEdit> widthEdit;
            std::shared_ptr<ftk::IntEdit> heightEdit;
            std::shared_ptr<ftk::HorizontalLayout> sizeEditLayout;
            // The edits report every change, including the ones made here
            // to show the custom size, which must not read as typed.
            bool sizeUpdating = false;
            std::shared_ptr<ImageExportWidget> imageWidget;
            std::shared_ptr<SeqExportWidget> seqWidget;
            std::shared_ptr<MovieExportWidget> movieWidget;
            std::shared_ptr<ftk::TabWidget> tabWidget;
            std::shared_ptr<ftk::FormLayout> formLayout;
            std::shared_ptr<ftk::VerticalLayout> layout;
            std::function<void(const ExportProgress&)> progressCallback;
            std::function<void()> makeCurrent;
            int64_t progressReported = -1;

            std::shared_ptr<ftk::Observer<models::ExportSettings> > settingsObserver;
            // What the export size is worked out from, so that the size shown
            // for it does not go stale while the tool is open.
            std::shared_ptr<ftk::Observer<tl::CompareOptions> > compareOptionsObserver;
            std::shared_ptr<ftk::Observer<tl::DisplayOptions> > displayOptionsObserver;
            std::shared_ptr<ftk::ListObserver<std::shared_ptr<tl::Timeline> > > compareObserver;

            std::shared_ptr<ftk::Timer> progressTimer;
            //! Told how an export requested by exportMovie() ended.
            std::function<void(bool)> doneCallback;
            // Set when a frame, or the writer finishing, reported an error:
            // the last frame can be written and the file still fail to
            // close, which otherwise read as an export that worked.
            bool exportFailed = false;
        };

        void ExportWidget::_init(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<models::FilesModel>& filesModel,
            const std::shared_ptr<models::ColorModel>& colorModel,
            const std::shared_ptr<models::ViewportModel>& viewportModel,
            const std::shared_ptr<models::SettingsModel>& settingsModel,
            const std::shared_ptr<models::TimeUnitsModel>& timeUnitsModel,
            const std::shared_ptr<IWidget>& parent)
        {
            ftk::IContainer::_init(context, "djv::ui::ExportWidget", parent);
            FTK_P();

            p.settings = settingsModel;
            p.filesModel = filesModel;
            p.colorModel = colorModel;
            p.viewportModel = viewportModel;

            p.dirEdit = ftk::FileEdit::create(context, ftk::FileBrowserMode::Dir);
            ftk::setScreenshotTag(p.dirEdit, "Export.Dir");

            p.renderSizeComboBox = djv::ui::ComboBox::create(context, models::getExportRenderSizeLabels());
            // "Default" is the one choice that is not a width, so it is the
            // one that needs saying.
            p.renderSizeComboBox->setTooltip(
                "\"Default\" is the size of what is being exported, with no "
                "scaling.\n"
                "The presets and \"Width\" scale to a width, with the height "
                "following the aspect ratio of what is being exported, "
                "rounded to an even number for a movie, which its codecs "
                "need.\n"
                "\"Custom\" is a width and height typed in, used as they are.");
            ftk::setScreenshotTag(p.renderSizeComboBox, "Export.RenderSize");
            p.sizeLabel = ftk::Label::create(context);
            p.sizeLabel->setTooltip("The size the export comes out at.");
            ftk::setScreenshotTag(p.sizeLabel, "Export.Size");
            p.widthEdit = ftk::IntEdit::create(context);
            p.widthEdit->setRange(customSizeMin, customSizeMax);
            p.widthEdit->setTooltip(
                "The width the export comes out at, used as it is. For a "
                "custom size a movie's codecs need even numbers; the export "
                "says if the codec cannot take the size.");
            ftk::setScreenshotTag(p.widthEdit, "Export.Width");
            p.heightEdit = ftk::IntEdit::create(context);
            p.heightEdit->setRange(customSizeMin, customSizeMax);
            p.heightEdit->setTooltip(
                "The height the export comes out at, used as it is. A movie's "
                "codecs need even numbers; the export says if the codec "
                "cannot take the size.");
            ftk::setScreenshotTag(p.heightEdit, "Export.Height");

            p.imageWidget = ImageExportWidget::create(
                context, settingsModel);
            p.seqWidget = SeqExportWidget::create(
                context, settingsModel, timeUnitsModel);
            p.movieWidget = MovieExportWidget::create(
                context, settingsModel, timeUnitsModel);

            p.layout = ftk::VerticalLayout::create(context);
            p.layout->setSpacingRole(ftk::SizeRole::SpacingSmall);
            auto vLayout = ftk::VerticalLayout::create(context, p.layout);
            vLayout->setMarginRole(ftk::SizeRole::Margin);
            p.formLayout = ftk::FormLayout::create(context, vLayout);
            p.formLayout->setSpacingRole(ftk::SizeRole::SpacingSmall);
            p.formLayout->addRow("Directory:", p.dirEdit);
            p.formLayout->addRow("Render size:", p.renderSizeComboBox);
            // One row showing whichever applies: the size as a label, a
            // width edit with the height it comes to, or both edits.
            p.sizeEditLayout = ftk::HorizontalLayout::create(context);
            p.sizeEditLayout->setSpacingRole(ftk::SizeRole::SpacingSmall);
            p.widthEdit->setParent(p.sizeEditLayout);
            p.heightEdit->setParent(p.sizeEditLayout);
            p.sizeLabel->setParent(p.sizeEditLayout);
            p.sizeLabel->setVAlign(ftk::VAlign::Center);
            p.formLayout->addRow("Size:", p.sizeEditLayout);
            // Under both of the ways of giving a width, since it is what
            // either of them comes to, and it is worth saying for the
            // default and the presets as much as for a typed width.
            p.tabWidget = ftk::TabWidget::create(context, p.layout);
            // Tag the tab bar rather than the whole tab widget so that
            // screenshot annotations point at the tabs.
            ftk::setScreenshotTag(p.tabWidget->getTabBar(), "Export.Tabs");
            p.tabWidget->addTab("Image", p.imageWidget);
            p.tabWidget->addTab("Sequence", p.seqWidget);
            p.tabWidget->addTab("Movie", p.movieWidget);

            // The form above the tabs and the one in each tab share a label
            // width, so the controls stay put from one tab to the next.
            ftk::setFormGroup(p.layout, ftk::FormGroup::create());

            p.layout->setHStretch(ftk::Stretch::Expanding);
            p.layout->setVStretch(ftk::Stretch::Expanding);
            _setWidget(p.layout);

            p.settingsObserver = ftk::Observer<models::ExportSettings>::create(
                p.settings->observeExport(),
                [this](const models::ExportSettings& value)
                {
                    _widgetUpdate(value);
                });

            p.compareOptionsObserver = ftk::Observer<tl::CompareOptions>::create(
                p.filesModel.lock()->observeCompareOptions(),
                [this](const tl::CompareOptions&)
                {
                    _sizeUpdate();
                });

            p.displayOptionsObserver = ftk::Observer<tl::DisplayOptions>::create(
                p.viewportModel.lock()->observeDisplayOptions(),
                [this](const tl::DisplayOptions&)
                {
                    _sizeUpdate();
                });

            p.dirEdit->setCallback(
                [this](const ftk::Path& value)
                {
                    FTK_P();
                    auto options = p.settings->getExport();
                    options.dir = value.get();
                    p.settings->setExport(options);
                });

            p.renderSizeComboBox->setIndexCallback(
                [this](int value)
                {
                    FTK_P();
                    auto options = p.settings->getExport();
                    options.renderSize = static_cast<models::ExportRenderSize>(value);
                    p.settings->setExport(options);
                });

            p.widthEdit->setCallback(
                [this](int value)
                {
                    FTK_P();
                    if (p.sizeUpdating)
                        return;
                    auto options = p.settings->getExport();
                    options.customWidth = value;
                    p.settings->setExport(options);
                });

            p.heightEdit->setCallback(
                [this](int value)
                {
                    FTK_P();
                    if (p.sizeUpdating)
                        return;
                    auto options = p.settings->getExport();
                    options.customHeight = value;
                    p.settings->setExport(options);
                });

            p.tabWidget->setCallback(
                [this](int value)
                {
                    FTK_P();
                    auto options = p.settings->getExport();
                    options.fileType = static_cast<models::ExportFileType>(value);
                    p.settings->setExport(options);
                });

            p.imageWidget->setExportCallback(
                [this]
                {
                    _export(models::ExportFileType::Image);
                });

            p.seqWidget->setExportCallback(
                [this]
                {
                    _export(models::ExportFileType::Seq);
                });

            p.movieWidget->setExportCallback(
                [this]
                {
                    _export(models::ExportFileType::Movie);
                });

            p.progressTimer = ftk::Timer::create(context);
            p.progressTimer->setRepeating(true);
        }

        ExportWidget::ExportWidget() :
            _p(new Private)
        {}

        ExportWidget::~ExportWidget()
        {}

        std::shared_ptr<ExportWidget> ExportWidget::create(
            const std::shared_ptr<ftk::Context>& context,
            const std::shared_ptr<models::FilesModel>& filesModel,
            const std::shared_ptr<models::ColorModel>& colorModel,
            const std::shared_ptr<models::ViewportModel>& viewportModel,
            const std::shared_ptr<models::SettingsModel>& settingsModel,
            const std::shared_ptr<models::TimeUnitsModel>& timeUnitsModel,
            const std::shared_ptr<IWidget>& parent)
        {
            auto out = std::shared_ptr<ExportWidget>(new ExportWidget);
            out->_init(
                context,
                filesModel,
                colorModel,
                viewportModel,
                settingsModel,
                timeUnitsModel,
                parent);
            return out;
        }

        void ExportWidget::setPlayer(const std::shared_ptr<tl::Player>& value)
        {
            FTK_P();
            p.player = value;
            if (p.player)
            {
                // Named for what is being exported rather than carried over
                // from the last export: a name that stays behind writes each
                // file of a session over the one before it.
                if (auto context = getContext())
                {
                    const std::vector<std::string> seqExts = tl::getExts(
                        context, static_cast<int>(tl::FileType::Seq));
                    models::ExportSettings options = p.settings->getExport();
                    models::getExportNames(
                        p.player->getPath(),
                        seqExts,
                        options.imageFileName,
                        options.seqFileName);
                    options.movieFileName = options.imageFileName;
                    p.settings->setExport(options);
                }

                // The comparison the player is running, which is not the
                // same news as the compare options. Turning a comparison on
                // with no "B" file chosen picks one, so the options change
                // first and the timeline that goes with them second;
                // without this the size would be worked out from the "A"
                // file alone and left there.
                p.compareObserver =
                    ftk::ListObserver<std::shared_ptr<tl::Timeline> >::create(
                        p.player->observeCompare(),
                        [this](const std::vector<std::shared_ptr<tl::Timeline> >&)
                        {
                            _sizeUpdate();
                        });
            }
            else
            {
                p.compareObserver.reset();
                _sizeUpdate();
            }
            p.imageWidget->setPlayer(value);
            p.seqWidget->setPlayer(value);
            p.movieWidget->setPlayer(value);
        }

        std::vector<ftk::ImageInfo> ExportWidget::_getInfos() const
        {
            FTK_P();
            std::vector<ftk::ImageInfo> out;
            if (p.player)
            {
                const tl::IOInfo& ioInfo = p.player->getIOInfo();
                if (!ioInfo.video.empty())
                {
                    out.push_back(ioInfo.video.front());
                    for (const auto& compare : p.player->getCompare())
                    {
                        // A source without video still takes a place in the
                        // layout, so that the sources stay lined up with the
                        // frames requested for them.
                        const tl::IOInfo& compareIOInfo = compare->getIOInfo();
                        out.push_back(
                            !compareIOInfo.video.empty() ?
                            compareIOInfo.video.front() :
                            ftk::ImageInfo());
                    }
                }
            }
            return out;
        }

        ftk::Size2I ExportWidget::_getDefaultSize() const
        {
            FTK_P();
            ftk::Size2I out;
            {
                const std::vector<ftk::ImageInfo> infos = _getInfos();
                const tl::AspectRatioOptions& aspectRatio =
                    p.viewportModel.lock()->getDisplayOptions().aspectRatio;
                out = tl::getRenderSize(
                    p.filesModel.lock()->getCompareOptions(),
                    aspectRatio,
                    infos);
                // The B comparison sizes itself from the B file, which there
                // need not be one of yet. Fall back to the A file so that the
                // export still has a size to work with; it renders the same
                // empty picture the viewport shows in the meantime.
                if (!out.isValid() && !infos.empty())
                {
                    out = tl::getRenderSize(infos.front(), aspectRatio);
                }
            }
            return out;
        }

        namespace
        {
            // Subsampled chroma covers the pixels in pairs, so a movie's
            // size has to be even: the nearest even number, from the exact
            // value so that a half rounds to the nearer of the two, and
            // never nothing.
            int roundEven(double value)
            {
                return std::max(2, static_cast<int>(std::lround(value / 2.0)) * 2);
            }
        }

        ftk::Size2I ExportWidget::_getWidthSize(int width, bool even) const
        {
            ftk::Size2I out;
            const ftk::Size2I size = _getDefaultSize();
            if (size.isValid())
            {
                out.w = std::clamp(width, customSizeMin, customSizeMax);
                const double h = out.w * size.h / static_cast<double>(size.w);
                out.h = std::clamp(
                    even ? roundEven(h) : static_cast<int>(std::lround(h)),
                    customSizeMin,
                    customSizeMax);
            }
            return out;
        }

        ftk::Size2I ExportWidget::_getExportSize(
            const models::ExportSettings& settings) const
        {
            ftk::Size2I out;
            // A height worked out from a width is rounded for a movie's
            // codecs. The source's own size and a custom size are used as
            // they are, and the writer says if the codec cannot take them.
            const bool even = models::ExportFileType::Movie == settings.fileType;
            switch (settings.renderSize)
            {
            case models::ExportRenderSize::Source:
                out = _getDefaultSize();
                break;
            case models::ExportRenderSize::Width:
                out = _getWidthSize(settings.customWidth, even);
                break;
            case models::ExportRenderSize::Custom:
                out.w = std::clamp(settings.customWidth, customSizeMin, customSizeMax);
                out.h = std::clamp(settings.customHeight, customSizeMin, customSizeMax);
                break;
            default:
                // A preset is a width like any other: taking its height as
                // well would squash anything that is not the shape it was
                // named for, since the export scales to fill rather than
                // letterboxing.
                out = _getWidthSize(models::getWidth(settings.renderSize), even);
                break;
            }
            return out;
        }

        void ExportWidget::_sizeUpdate()
        {
            FTK_P();
            const auto settings = p.settings->getExport();
            const bool width = models::ExportRenderSize::Width == settings.renderSize;
            const bool custom = models::ExportRenderSize::Custom == settings.renderSize;
            p.widthEdit->setVisible(width || custom);
            p.heightEdit->setVisible(custom);
            p.sizeLabel->setVisible(!custom);
            // Blank until there is something to take a size from, which is
            // also when there is nothing to export. With a width typed in,
            // the label is the height it comes to.
            const ftk::Size2I size = _getExportSize(settings);
            std::string text;
            if (size.isValid())
            {
                text = width ?
                    ftk::Format("x {0}").arg(size.h).str() :
                    ftk::Format("{0} x {1}").arg(size.w).arg(size.h).str();
            }
            p.sizeLabel->setText(text);
            p.sizeUpdating = true;
            p.widthEdit->setValue(settings.customWidth);
            p.heightEdit->setValue(settings.customHeight);
            p.sizeUpdating = false;
        }

        void ExportWidget::_widgetUpdate(const models::ExportSettings& settings)
        {
            FTK_P();
            p.dirEdit->setPath(ftk::Path(settings.dir));
            p.renderSizeComboBox->setCurrentIndex(static_cast<int>(settings.renderSize));
            _sizeUpdate();
            p.tabWidget->setCurrent(static_cast<int>(settings.fileType));
        }

        OTIO_NS::TimeRange ExportWidget::_getExportRange(
            models::ExportFileType fileType) const
        {
            FTK_P();
            OTIO_NS::TimeRange out;
            if (p.player)
            {
                switch (fileType)
                {
                case models::ExportFileType::Image:
                    out = OTIO_NS::TimeRange(
                        p.player->getCurrentTime(),
                        OTIO_NS::RationalTime(1.0, p.player->getTimeRange().duration().rate()));
                    break;
                default:
                    out = p.player->getInOutRange();
                    break;
                }
            }
            return out;
        }

        void ExportWidget::exportMovie(
            bool overwrite,
            const std::function<void(bool)>& callback)
        {
            FTK_P();
            const auto done = [this, callback](bool value)
            {
                // Copied out first: this runs from inside the function it
                // is about to clear, and clearing it destroys what it
                // captured.
                const auto callbackCopy = callback;
                _p->doneCallback = nullptr;
                if (callbackCopy)
                {
                    callbackCopy(value);
                }
            };
            if (!p.player || p.exportData)
            {
                _error(!p.player ? "No file to export" : "An export is already running");
                done(false);
                return;
            }
            const auto options = p.settings->getExport();
            const auto fileType = models::ExportFileType::Movie;
            if (!overwrite &&
                getExportExists(options, fileType, _getExportRange(fileType)))
            {
                _error(ftk::Format("Output file already exists: \"{0}\"").
                    arg(ftk::Path(options.dir, options.movieFileName + options.movieExt).get()));
                done(false);
                return;
            }
            p.exportFailed = false;
            p.doneCallback = done;
            _exportStart(fileType);
            // A start that failed has reported already and left nothing
            // running to finish.
            if (!p.exportData && p.doneCallback)
            {
                p.doneCallback(false);
            }
        }

        void ExportWidget::_error(const std::string& value)
        {
            FTK_P();
            p.exportFailed = true;
            // Logged as well as shown: a scripted export has nobody watching
            // the dialog, and the log is where it would look.
            if (auto context = getContext())
            {
                context->log("djv::ui::ExportWidget", value, ftk::LogType::Error);
            }
        }

        void ExportWidget::_export(models::ExportFileType fileType)
        {
            FTK_P();
            if (!p.player)
                return;
            if (p.exportData)
            {
                if (auto context = getContext())
                {
                    context->getSystem<ftk::DialogSystem>()->message(
                        "Export",
                        "An export is already running: cancel it in the status bar first.",
                        getWindow());
                }
                return;
            }
            // Ask before writing over anything. The file names are worked out
            // from a base name and the frame numbers, so the same export runs
            // twice write the same files: overwriting is easy to do without
            // meaning to, and a rendered sequence is expensive to lose.
            const auto options = p.settings->getExport();
            const OTIO_NS::TimeRange range = _getExportRange(fileType);
            if (getExportExists(options, fileType, range))
            {
                // The names are in the tool, a click away from the button
                // that opened this, so the state of things is all the dialog
                // has to carry. A sequence is more than one file.
                //
                // The button says what it does rather than answering a
                // question the text asks, so that agreeing to it does not
                // depend on having read the text: "(exists)" beside the file
                // name was missed for the same reason a "Yes" would be.
                const std::string text =
                    models::ExportFileType::Seq == fileType ?
                    "Output files already exist; overwrite?" :
                    "Output file already exists; overwrite?";
                if (auto context = getContext())
                {
                    context->getSystem<ftk::DialogSystem>()->confirm(
                        "Export",
                        text,
                        getWindow(),
                        [this, fileType](bool value)
                        {
                            if (value)
                            {
                                _exportStart(fileType);
                            }
                        },
                        "Overwrite");
                }
                return;
            }
            _exportStart(fileType);
        }

        void ExportWidget::_exportStart(models::ExportFileType fileType)
        {
            FTK_P();
            if (p.player)
            {
                auto context = getContext();
                try
                {
                    const tl::IOInfo ioInfo = p.player->getIOInfo();
                    if (ioInfo.video.empty())
                    {
                        throw std::runtime_error("No video to render");
                    }
                    p.exportData.reset(new Private::ExportData);
                    p.exportData->fileType = fileType;

                    // Get the time range.
                    const auto options = p.settings->getExport();
                    p.exportData->range = _getExportRange(fileType);
                    p.exportData->frame = p.exportData->range.start_time().value();

                    // Get the video sources. The export renders what the
                    // viewport shows, so the files being compared with the A
                    // file are laid out alongside it rather than dropped.
                    const auto& displayOptions = p.viewportModel.lock()->getDisplayOptions();
                    p.exportData->compareOptions =
                        p.filesModel.lock()->getCompareOptions();
                    const std::vector<ftk::ImageInfo> infos = _getInfos();
                    const ftk::Size2I compareSize = _getDefaultSize();

                    // Get the render size.
                    p.exportData->info.size = _getExportSize(options);

                    // Check the output directory before anything is rendered,
                    // rather than letting each writer report it in its own way.
                    // An empty one is an error and not an implicit write to
                    // wherever the application happens to be running: the field
                    // is filled in with a real directory, so clearing it is
                    // something the user did.
                    if (options.dir.empty())
                    {
                        throw std::runtime_error("No export directory");
                    }
                    if (!std::filesystem::is_directory(
                        ftk::toFileSystem(options.dir)))
                    {
                        throw std::runtime_error(
                            ftk::Format("Directory not found: \"{0}\"").
                            arg(options.dir).str());
                    }

                    // Get the export path.
                    const std::string fileName = getExportFileName(
                        options,
                        fileType,
                        static_cast<int64_t>(
                            p.exportData->range.start_time().value()));
                    p.exportData->path = ftk::Path(options.dir, fileName);

                    // Get the writer.
                    auto ioSystem = context->getSystem<tl::WriteSystem>();
                    auto plugin = ioSystem->getPlugin(p.exportData->path);
                    if (!plugin)
                    {
                        throw std::runtime_error(
                            ftk::Format("Cannot open: \"{0}\"").arg(p.exportData->path.get()));
                    }
                    p.exportData->info.type = ioInfo.video.front().type;
                    p.exportData->info = plugin->getInfo(p.exportData->info);
                    if (ftk::ImageType::None == p.exportData->info.type)
                    {
                        p.exportData->info.type = ftk::ImageType::RGBA_U8;
                    }
                    p.exportData->boxes = scaleBoxes(
                        tl::getBoxes(
                            p.exportData->compareOptions,
                            displayOptions.aspectRatio,
                            infos),
                        compareSize,
                        p.exportData->info.size);
                    if (!ftk::gl::OffscreenBuffer::canRead(p.exportData->info.type))
                    {
                        throw std::runtime_error(
                            ftk::Format("Cannot open: \"{0}\"").arg(p.exportData->path.get()));
                    }
                    const double speed = p.player->getSpeed();
                    tl::IOInfo outputInfo;
                    outputInfo.video.push_back(p.exportData->info);
                    outputInfo.videoTime = OTIO_NS::TimeRange(
                        OTIO_NS::RationalTime(0.0, speed),
                        p.exportData->range.duration().rescaled_to(speed));
                    if (models::ExportFileType::Movie == fileType)
                    {
                        // A movie's frames start at zero, so where it came
                        // from in the timeline is only recoverable from the
                        // start timecode. Rates that have no timecode of
                        // their own are left without one rather than given a
                        // wrong one.
                        try
                        {
                            outputInfo.tags["timecode"] =
                                p.exportData->range.start_time().to_timecode();
                        }
                        catch (const std::exception&)
                        {}
                    }
#if defined(TLRENDER_FFMPEG_PLUGIN)
                    if (models::ExportFileType::Movie == fileType &&
                        ioInfo.audio.isValid() &&
                        std::dynamic_pointer_cast<tl::ffmpeg::WritePlugin>(plugin))
                    {
                        p.exportData->hasAudio = true;
                        outputInfo.audio = ioInfo.audio;
                        outputInfo.audioTime = OTIO_NS::TimeRange(
                            OTIO_NS::RationalTime(0.0, ioInfo.audio.sampleRate),
                            p.exportData->range.duration().rescaled_to(ioInfo.audio.sampleRate));
                        p.exportData->audioStartSeconds =
                            p.exportData->range.start_time().rescaled_to(1.0).value();
                        p.exportData->audioDurationSeconds =
                            p.exportData->range.duration().rescaled_to(1.0).value();
                    }
#endif // TLRENDER_FFMPEG_PLUGIN

                    // What the output pixels are. The export bakes the
                    // display transform, so the color description written
                    // is the display's; an unrecognized display writes
                    // nothing rather than guessing. Without color
                    // management the source pixels pass through, and the
                    // source's description with them.
                    const tl::OCIOOptions ocioOptions =
                        p.colorModel.lock()->getOCIOOptions();
                    if (ocioOptions.enabled &&
                        !ocioOptions.display.empty() &&
                        !ocioOptions.view.empty())
                    {
                        const ftk::ImageTags colorTags =
                            tl::getDisplayColorTags(
                                ocioOptions,
                                models::ExportFileType::Movie != fileType);
                        outputInfo.tags.insert(
                            colorTags.begin(),
                            colorTags.end());
                    }
                    else
                    {
                        for (const auto& tag :
                            { "Color Primaries", "Color Transfer", "Chromaticities" })
                        {
                            const auto i = ioInfo.tags.find(tag);
                            if (i != ioInfo.tags.end())
                            {
                                outputInfo.tags[tag] = i->second;
                            }
                        }
                    }

                    // The preset carries the options and which writer does
                    // the work; an unknown name, or one this build cannot
                    // write, falls back to the first preset rather than
                    // exporting with nothing set.
                    tl::IOOptions ioOptions;
#if defined(TLRENDER_FFMPEG_PLUGIN)
                    const auto presets =
                        ioSystem->getPlugin<tl::ffmpeg::WritePlugin>()->getWritePresets();
                    const tl::ffmpeg::WritePreset* preset = &presets.front();
                    for (const auto& i : presets)
                    {
                        if (i.name == options.moviePreset)
                        {
                            preset = &i;
                            break;
                        }
                    }
                    if (preset->command)
                    {
                        // The settings' paths, so a custom ffmpeg is
                        // honoured.
                        ioOptions = p.settings->getIOOptions();
                    }
                    for (const auto& i : preset->options)
                    {
                        ioOptions[i.first] = i.second;
                    }
                    if (!preset->command &&
                        !options.movieAudioCodec.empty() &&
                        options.movieAudioCodec != "Auto")
                    {
                        ioOptions["FFmpeg/AudioCodec"] = options.movieAudioCodec;
                    }
#endif // TLRENDER_FFMPEG_PLUGIN
                    p.exportData->writer = plugin->write(p.exportData->path, outputInfo, ioOptions);

                    // Create the renderer.
                    p.exportData->ocioOptions = ocioOptions;
                    p.exportData->lutOptions = p.colorModel.lock()->getLUTOptions();
                    // Each file's alpha blend, the same as the viewport.
                    {
                        auto viewportModel = p.viewportModel.lock();
                        const auto active = p.filesModel.lock()->getActive();
                        p.exportData->imageOptions.clear();
                        for (size_t i = 0; i < infos.size(); ++i)
                        {
                            p.exportData->imageOptions.push_back(
                                models::getFileImageOptions(
                                    viewportModel->getImageOptions(),
                                    viewportModel->getAlphaBlendAuto(),
                                    i < active.size() && active[i] ?
                                        active[i]->path :
                                        ftk::Path()));
                        }
                    }
                    p.exportData->displayOptions = std::vector<tl::DisplayOptions>(
                        infos.size(),
                        displayOptions);
                    // Each file's resolved input color space, the same as
                    // the viewport, so the export bakes what the viewport
                    // shows.
                    const auto resolvedInputs =
                        p.colorModel.lock()->observeResolvedInputs()->get();
                    for (size_t i = 0;
                        i < p.exportData->displayOptions.size() &&
                            i < resolvedInputs.size();
                        ++i)
                    {
                        p.exportData->displayOptions[i].ocioInput = resolvedInputs[i];
                    }
                    p.exportData->render = tl::gl::Render::create(
                        context->getLogSystem(),
                        context->getSystem<ftk::FontSystem>());
                    {
                        // The same per layer resolution as the viewport, so
                        // the export bakes what the viewport shows.
                        const auto colorModel = p.colorModel.lock();
                        p.exportData->render->setOCIOInputResolver(
                            [colorModel](const std::string& path, const ftk::ImageTags& tags)
                            {
                                return colorModel->getOCIOOptions().input.empty() ?
                                    colorModel->resolveInput(path, tags) :
                                    std::string();
                            });
                    }
                    if (p.viewportModel.lock()->getAlphaBlendAuto())
                    {
                        p.exportData->render->setAlphaBlendResolver(
                            [](const std::string& path) -> std::optional<ftk::AlphaBlend>
                            {
                                return models::getFileAlphaBlend(ftk::Path(path));
                            });
                    }
                    ftk::gl::OffscreenBufferOptions offscreenBufferOptions;
                    // The wipe comparison masks with the stencil buffer, so
                    // the buffer needs one. Paired with depth, as the
                    // viewport does, for the combined format rather than a
                    // stencil-only attachment.
                    if (!ftk::gl::isGLES())
                    {
                        offscreenBufferOptions.depth = ftk::gl::OffscreenDepth::_24;
                    }
                    offscreenBufferOptions.stencil = ftk::gl::OffscreenStencil::_8;
                    p.exportData->buffer = ftk::gl::OffscreenBuffer::create(
                        p.exportData->info.size,
                        ftk::gl::getRenderableType(ftk::gl::getTextureType(p.exportData->colorBuffer)),
                        offscreenBufferOptions);

                    // What is read, taken now: the export runs in the
                    // background and the player may change under it.
                    p.exportData->timeline = p.player->getTimeline();
                    p.exportData->compare = p.player->getCompare();
                    p.exportData->compareVideoLayers = p.player->getCompareVideoLayers();
                    p.exportData->videoLayer = p.player->getVideoLayer();
                    p.exportData->timeRange = p.player->getTimeRange();
                    p.exportData->compareTime = p.player->getCompareTime();
                    p.exportData->readOptions = p.exportData->timeline->getOptions().ioOptions;
                    p.exportData->speed = speed;
                    p.exportData->requestFrame = p.exportData->frame;

                    // The writer's thread.
                    Private::ExportData* d = p.exportData.get();
                    d->thread = std::thread(
                        [d]
                        {
#if defined(FTK_SDL3)
                            SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
#endif // FTK_SDL3
                            try
                            {
                                while (true)
                                {
                                    std::pair<OTIO_NS::RationalTime, std::shared_ptr<ftk::Image> > item;
                                    {
                                        std::unique_lock<std::mutex> lock(d->mutex);
                                        d->cv.wait(
                                            lock,
                                            [d]
                                            {
                                                return d->cancel || !d->queue.empty() || d->rendered;
                                            });
                                        if (d->cancel)
                                        {
                                            break;
                                        }
                                        if (d->queue.empty())
                                        {
                                            // Every frame written.
                                            lock.unlock();
                                            d->writer->finish();
                                            break;
                                        }
                                        item = std::move(d->queue.front());
                                        d->queue.pop_front();
                                    }
                                    d->cv.notify_all();
                                    d->writer->writeVideo(item.first, item.second);
                                    ++d->written;

                                    // The audio, as far as the video has got.
                                    if (d->hasAudio)
                                    {
                                        const double videoSeconds = OTIO_NS::RationalTime(
                                            d->written.load(),
                                            d->speed).rescaled_to(1.0).value();
                                        while (d->audioSeconds <
                                            std::min(videoSeconds, d->audioDurationSeconds))
                                        {
                                            // One second of audio from the
                                            // timeline, the layers mixed.
                                            auto frame = d->timeline->getAudio(
                                                d->audioStartSeconds + d->audioSeconds).future.get();
                                            std::vector<std::shared_ptr<tl::Audio> > layers;
                                            for (const auto& layer : frame.layers)
                                            {
                                                if (layer.audio)
                                                {
                                                    layers.push_back(layer.audio);
                                                }
                                            }
                                            auto audio = tl::mixAudio(layers, 1.F);
                                            if (audio && audio->isValid())
                                            {
                                                // The last of it trimmed to the
                                                // range.
                                                const double remaining =
                                                    d->audioDurationSeconds - d->audioSeconds;
                                                if (remaining < 1.0)
                                                {
                                                    const size_t sampleCount = std::min(
                                                        audio->getSampleCount(),
                                                        static_cast<size_t>(
                                                            remaining * audio->getInfo().sampleRate + .5));
                                                    auto tmp = tl::Audio::create(audio->getInfo(), sampleCount);
                                                    std::memcpy(
                                                        tmp->getData(),
                                                        audio->getData(),
                                                        tmp->getByteCount());
                                                    audio = tmp;
                                                }
                                                const OTIO_NS::TimeRange timeRange(
                                                    OTIO_NS::RationalTime(
                                                        d->audioSamples,
                                                        audio->getInfo().sampleRate),
                                                    OTIO_NS::RationalTime(
                                                        audio->getSampleCount(),
                                                        audio->getInfo().sampleRate));
                                                d->writer->writeAudio(timeRange, audio);
                                                d->audioSamples += audio->getSampleCount();
                                            }
                                            d->audioSeconds += 1.0;
                                        }
                                    }
                                }
                            }
                            catch (const std::exception& e)
                            {
                                std::unique_lock<std::mutex> lock(d->mutex);
                                d->error = e.what();
                            }
                            d->done = true;
                        });

                    // Rendered from the window's loop, a little at a time,
                    // in the background: the window goes on as before, and
                    // the status bar says where it has got to.
                    p.progressReported = -1;
                    _progress(true, false);
                    p.progressTimer->start(
                        std::chrono::microseconds(500),
                        [this]
                        {
                            _exportTick();
                        });
                }
                catch (const std::exception& e)
                {
                    p.progressTimer->stop();
                    // Nothing is left running: an export that failed to
                    // start would otherwise read as one in progress.
                    p.exportData.reset();
                    _error(e.what());
                    context->getSystem<ftk::DialogSystem>()->message(
                        "ERROR",
                        ftk::Format("Error: {0}").arg(e.what()),
                        getWindow());
                    if (p.doneCallback)
                    {
                        p.doneCallback(false);
                    }
                }
            }
        }

        void ExportWidget::setProgressCallback(
            const std::function<void(const ExportProgress&)>& value)
        {
            _p->progressCallback = value;
        }

        void ExportWidget::setMakeCurrent(const std::function<void()>& value)
        {
            _p->makeCurrent = value;
        }

        void ExportWidget::cancelExport()
        {
            FTK_P();
            if (!p.exportData)
                return;
            if (auto context = getContext())
            {
                context->log(
                    "djv::ui::ExportWidget",
                    ftk::Format("Export cancelled: \"{0}\"").arg(p.exportData->path.get()));
            }
            _exportEnd(false, std::string());
        }

        void ExportWidget::_progress(bool active, bool finished)
        {
            FTK_P();
            if (!p.progressCallback || !p.exportData)
                return;
            ExportProgress progress;
            progress.active = active;
            progress.finished = finished;
            progress.written = p.exportData->written.load();
            progress.total = static_cast<int64_t>(p.exportData->range.duration().value());
            progress.fileName = p.exportData->path.getFileName();
            if (active && progress.written == p.progressReported)
                return;
            p.progressReported = progress.written;
            p.progressCallback(progress);
        }

        void ExportWidget::_exportEnd(bool finished, const std::string& error)
        {
            FTK_P();
            p.progressTimer->stop();
            if (!error.empty())
            {
                _error(error);
                if (auto context = getContext())
                {
                    context->getSystem<ftk::DialogSystem>()->message(
                        "ERROR",
                        ftk::Format("Error: {0}").arg(error),
                        getWindow());
                }
            }
            _progress(false, finished);
            // Stops and waits for the writer's thread.
            p.exportData.reset();
            if (p.doneCallback)
            {
                p.doneCallback(finished);
            }
        }

        void ExportWidget::_exportTick()
        {
            FTK_P();
            if (!p.exportData)
            {
                p.progressTimer->stop();
                return;
            }
            Private::ExportData& d = *p.exportData;

            // The writer is done, or failed.
            {
                std::string error;
                {
                    std::unique_lock<std::mutex> lock(d.mutex);
                    error = d.error;
                }
                if (!error.empty())
                {
                    _exportEnd(false, error);
                    return;
                }
            }
            if (d.done)
            {
                _exportEnd(true, std::string());
                return;
            }

            try
            {
                const int64_t end = d.range.end_time_inclusive().value();
                const double rate = d.range.duration().rate();

                // Ask for the frames ahead, the A file's and each it is
                // compared with, with the time mapping the player uses so
                // each is the frame that was on screen.
                while (d.pending.size() < 6 && d.requestFrame <= end)
                {
                    const OTIO_NS::RationalTime t(d.requestFrame, rate);
                    auto ioOptions = d.readOptions;
                    ioOptions["Layer"] = ftk::Format("{0}").arg(d.videoLayer);
                    Private::ExportData::Pending pending;
                    pending.frame = d.requestFrame;
                    pending.requests.push_back(d.timeline->getVideo(t, ioOptions));
                    for (size_t i = 0; i < d.compare.size(); ++i)
                    {
                        const OTIO_NS::RationalTime compareTime = tl::getCompareTime(
                            t,
                            d.timeRange,
                            d.compare[i]->getTimeRange(),
                            d.compareTime);
                        ioOptions["Layer"] = ftk::Format("{0}").arg(
                            i < d.compareVideoLayers.size() ?
                            d.compareVideoLayers[i] :
                            d.videoLayer);
                        pending.requests.push_back(d.compare[i]->getVideo(compareTime, ioOptions));
                    }
                    d.pending.push_back(std::move(pending));
                    ++d.requestFrame;
                }

                // Render what has arrived, for a few milliseconds at most,
                // so the window keeps its pace.
                const auto tickStart = std::chrono::steady_clock::now();
                bool current = false;
                while (!d.pending.empty() &&
                    std::chrono::steady_clock::now() - tickStart < std::chrono::milliseconds(8))
                {
                    auto& pending = d.pending.front();
                    bool ready = true;
                    for (auto& request : pending.requests)
                    {
                        if (request.future.valid() &&
                            request.future.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                        {
                            ready = false;
                            break;
                        }
                    }
                    if (!ready)
                        break;
                    {
                        std::unique_lock<std::mutex> lock(d.mutex);
                        if (d.queue.size() >= 3)
                            break;
                    }

                    std::vector<tl::VideoFrame> videoFrame;
                    for (auto& request : pending.requests)
                    {
                        videoFrame.push_back(request.future.get());
                    }

                    if (!current)
                    {
                        if (p.makeCurrent)
                        {
                            p.makeCurrent();
                        }
                        current = true;
                    }
                    std::shared_ptr<ftk::Image> image;
                    {
                        ftk::gl::OffscreenBufferBinding binding(d.buffer);
                        d.render->begin(d.info.size);
                        d.render->setOCIOOptions(d.ocioOptions);
                        d.render->setLUTOptions(d.lutOptions);
                        d.render->drawVideo(
                            videoFrame,
                            d.boxes,
                            d.imageOptions,
                            d.displayOptions,
                            d.compareOptions,
                            d.colorBuffer);
                        d.render->end();
                        image = d.buffer->read(d.info);
                    }

                    // The sequence writers name each file from the time it
                    // is written at, so those keep the frame numbers of the
                    // timeline -- which is what the file name shown in the
                    // tool promises. A movie has no frame numbers in its
                    // name and the time becomes the presentation timestamp,
                    // so it starts at zero.
                    const int64_t start = d.range.start_time().value();
                    const OTIO_NS::RationalTime t2(
                        models::ExportFileType::Movie == d.fileType ?
                            pending.frame - start :
                            pending.frame,
                        d.speed);
                    {
                        std::unique_lock<std::mutex> lock(d.mutex);
                        d.queue.push_back(std::make_pair(t2, image));
                    }
                    d.cv.notify_all();
                    d.pending.pop_front();
                    d.frame = pending.frame + 1;
                    if (d.frame > end)
                    {
                        {
                            std::unique_lock<std::mutex> lock(d.mutex);
                            d.rendered = true;
                        }
                        d.cv.notify_all();
                    }
                }
            }
            catch (const std::exception& e)
            {
                _exportEnd(false, e.what());
                return;
            }
            _progress(true, false);
        }
    }
}
