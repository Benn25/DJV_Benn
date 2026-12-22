// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#include <djv/App/AppPrivate.h>

#include <djv/Models/MarkersModel.h>
#include <djv/Models/SettingsModel.h>

#include <tlRender/Timeline/FrameSignature.h>

#include <ftk/Core/Format.h>

#include <algorithm>

namespace djv
{
    namespace app
    {
        namespace
        {
            //! How far from the frame before a cut must be, in the mean
            //! difference of the signatures: two frames of different shots.
            const float cutDistance = .035F;

            //! How many times further than its neighbours a cut must be. A
            //! fast move or a flicker changes every frame a lot, and its
            //! neighbours as much; a cut is one change, alone.
            const float cutRatio = 3.F;

            //! The neighbours a cut is compared with, either side.
            const int64_t cutNeighbours = 2;

            //! What a cut marker is called, which also tells it from the
            //! markers people put down.
            const std::string cutName = "Cut";

            const ftk::Color4F cutColor(.4F, .65F, .8F);
        }

        void App::_cutMarkersTick()
        {
            FTK_P();
            auto& c = p.cutMarkers;
            const bool enabled = p.settingsModel->getPlayback().cutMarkers;
            const auto& player = p.player->get();
            const std::string path = player ? player->getPath().get() : std::string();

            // The markers belong to the file shown: another file, or the
            // setting turned off, takes them away. A marker that was written
            // in is somebody's note now, and stays.
            const bool fileChanged = path != c.path;
            if (fileChanged || (!enabled && c.enabled))
            {
                if (!c.markerIds.empty())
                {
                    const bool modified = p.reviewModified;
                    const auto markers = p.markersModel->getMarkers();
                    for (const auto& marker : markers)
                    {
                        if (std::find(c.markerIds.begin(), c.markerIds.end(), marker.id) !=
                            c.markerIds.end() &&
                            marker.text.empty())
                        {
                            p.markersModel->remove(marker.id);
                        }
                    }
                    p.reviewModified = modified;
                    _updateWindowTitle();
                }
                // A new file's player was made with the setting as it is;
                // the same file's goes on as it was, to be turned off below.
                const bool wasEnabled = c.enabled;
                c = Private::CutMarkers();
                c.path = path;
                c.enabled = fileChanged ? enabled : wasEnabled;
            }
            if (player && enabled != c.enabled)
            {
                player->setFrameSignatures(enabled);
                if (enabled)
                {
                    // Turned on with the frames already read: they are read
                    // again for their signatures.
                    player->clearCache();
                }
            }
            c.enabled = enabled;
            if (!player || !enabled)
                return;

            const auto signatures = player->takeFrameSignatures();
            if (signatures.empty())
                return;

            const OTIO_NS::TimeRange& timeRange = player->getTimeRange();
            const double rate = timeRange.duration().rate();
            const int64_t first = static_cast<int64_t>(timeRange.start_time().round().value());
            const int64_t last = static_cast<int64_t>(
                timeRange.end_time_inclusive().round().value());

            // The distances the new signatures change, and from them the
            // frames whose verdict may change.
            std::set<int64_t> candidates;
            for (const auto& i : signatures)
            {
                const int64_t frame = static_cast<int64_t>(i.first.round().value());
                c.signatures[frame] = i.second;
                for (const int64_t f : { frame, frame + 1 })
                {
                    const auto a = c.signatures.find(f - 1);
                    const auto b = c.signatures.find(f);
                    if (a != c.signatures.end() && b != c.signatures.end())
                    {
                        c.distances[f] = tl::getSignatureDistance(a->second, b->second);
                        for (int64_t j = f - cutNeighbours; j <= f + cutNeighbours; ++j)
                        {
                            candidates.insert(j);
                        }
                    }
                }
            }

            std::vector<int64_t> found;
            for (const int64_t f : candidates)
            {
                const auto i = c.distances.find(f);
                if (i == c.distances.end() || i->second < cutDistance || c.cuts.count(f))
                    continue;
                // Decided once the neighbours are known: the frames either
                // side, unless the range ends there.
                bool ready = true;
                float neighbours = 0.F;
                for (int64_t j = f - cutNeighbours; j <= f + cutNeighbours; ++j)
                {
                    if (j == f)
                        continue;
                    const auto k = c.distances.find(j);
                    if (k != c.distances.end())
                    {
                        neighbours = std::max(neighbours, k->second);
                    }
                    else if ((j == f - 1 && j > first) || (j == f + 1 && j <= last))
                    {
                        ready = false;
                    }
                }
                if (ready && i->second >= cutRatio * std::max(neighbours, .005F))
                {
                    found.push_back(f);
                }
            }
            if (found.empty())
                return;

            // Found, not made: the review is not changed by them.
            const bool modified = p.reviewModified;
            const auto markers = p.markersModel->getMarkers();
            for (const int64_t f : found)
            {
                c.cuts.insert(f);
                const OTIO_NS::RationalTime time(static_cast<double>(f), rate);
                const bool taken = std::any_of(
                    markers.begin(),
                    markers.end(),
                    [time](const models::ReviewMarker& marker)
                    {
                        return marker.range.has_value() &&
                            marker.range->start_time().rescaled_to(time.rate()).round() == time;
                    });
                if (taken)
                    continue;
                const std::string id = p.markersModel->add(
                    OTIO_NS::TimeRange(time, OTIO_NS::RationalTime(1.0, rate)),
                    cutName,
                    std::string());
                p.markersModel->updateColor(id, cutColor);
                c.markerIds.push_back(id);
            }
            p.reviewModified = modified;
            _updateWindowTitle();
            std::string frames;
            for (const int64_t f : found)
            {
                frames += (frames.empty() ? "" : " ") + std::to_string(f);
            }
            _context->log(
                "djv::app::App",
                ftk::Format("Cut markers at {0} ({1} frames compared)").
                    arg(frames).
                    arg(c.distances.size()));
        }
    }
}
