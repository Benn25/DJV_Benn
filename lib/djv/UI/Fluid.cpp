// SPDX-License-Identifier: BSD-3-Clause
// Copyright Contributors to the DJV project.

#include <djv/UI/Fluid.h>

#if defined(FTK_SDL3)
#include <SDL3/SDL.h>
#endif // FTK_SDL3

#include <algorithm>
#include <cmath>

namespace djv
{
    namespace ui
    {
        namespace
        {
            //! The size of the screen the main window is on, in pixels.
            void getScreenSize(int& w, int& h)
            {
                w = 0;
                h = 0;
#if defined(FTK_SDL3)
                int count = 0;
                if (SDL_Window** windows = SDL_GetWindows(&count))
                {
                    // The main window is the first made.
                    if (count > 0)
                    {
                        if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(
                            SDL_GetDisplayForWindow(windows[0])))
                        {
                            const float density = mode->pixel_density > 0.F ? mode->pixel_density : 1.F;
                            w = static_cast<int>(std::lround(mode->w * density));
                            h = static_cast<int>(std::lround(mode->h * density));
                        }
                    }
                    SDL_free(windows);
                }
#endif // FTK_SDL3
            }
        }

        int getScreenHeight()
        {
            int w = 0;
            int h = 0;
            getScreenSize(w, h);
            return h;
        }

        float getScreenDisplayScale(float scaleAt4K)
        {
            int w = 0;
            int h = 0;
            getScreenSize(w, h);
            const int side = std::min(w, h);
            if (side <= 0)
                return scaleAt4K;
            // To a hundredth: a scale that differs by less draws the same,
            // and every change lays the whole interface out again.
            const float out = std::round(scaleAt4K * side / 2160.F * 100.F) / 100.F;
            return std::max(.5F, out);
        }

        int getScreenWidth()
        {
            int out = 0;
#if defined(FTK_SDL3)
            int count = 0;
            if (SDL_Window** windows = SDL_GetWindows(&count))
            {
                // The main window is the first made.
                if (count > 0)
                {
                    if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(
                        SDL_GetDisplayForWindow(windows[0])))
                    {
                        out = static_cast<int>(std::lround(
                            mode->w * (mode->pixel_density > 0.F ? mode->pixel_density : 1.F)));
                    }
                }
                SDL_free(windows);
            }
#endif // FTK_SDL3
            return out;
        }

        int getFluidMinWidth(float displayScale)
        {
            const int screenWidth = getScreenWidth();
            return screenWidth > 0 ?
                static_cast<int>(std::lround(screenWidth * .05F)) :
                static_cast<int>(std::lround(100 * displayScale));
        }
    }
}
