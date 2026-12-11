#pragma once

inline int ShiftWheelMultiplier(DisplayModel* dm, bool shift, bool alt) {
    if (!shift || alt || !dm || dm->NeedHScroll() || gGlobalPrefs->shiftScrollSpeed <= 1) {
        return 1;
    }
    INPUT_MESSAGE_SOURCE source{};
    if (GetCurrentInputMessageSource(&source) && source.deviceType == IMDT_TOUCHPAD) {
        return 1;
    }
    return std::min(gGlobalPrefs->shiftScrollSpeed, 10);
}

inline void WheelFlipPages(DocController* ctrl, int& accumulated, int delta, int threshold, bool accelerated) {
    accumulated += delta;
    const int steps = accumulated / threshold;
    if (steps == 0) {
        return;
    }
    const int direction = steps > 0 ? 1 : -1;
    const int count = accelerated ? std::abs(steps) : 1;
    accumulated -= direction * count * threshold;
    for (int step = 0; step < count; ++step) {
        if (!(direction > 0 ? ctrl->GoToPrevPage() : ctrl->GoToNextPage())) {
            break;
        }
    }
}
