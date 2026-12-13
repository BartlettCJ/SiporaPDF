/* License: Simplified BSD (see COPYING.BSD) */
#pragma once

// Page layout used in presentation mode: the non-continuous form of a layout.
// Single page and continuous show one page, facing and continuous facing show
// two facing pages, book view and continuous book view show the cover alone and
// then pairs. Presentation mode accepts only layouts for which this returns the
// layout itself. Requires the DisplayMode enum (Settings.h).
inline DisplayMode PresentationDisplayMode(DisplayMode mode) {
    switch (mode) {
        case DisplayMode::Facing:
        case DisplayMode::ContinuousFacing:
            return DisplayMode::Facing;
        case DisplayMode::BookView:
        case DisplayMode::ContinuousBookView:
            return DisplayMode::BookView;
        default:
            return DisplayMode::SinglePage;
    }
}
