# Upstream files changed by the scrolling and overview features

- `cmd/gen-settings.ts` and `src/Settings.h` define and serialize the Shift+wheel multiplier.
- `src/Canvas.cpp` routes Shift+wheel input to the existing vertical scrolling paths when the view has no horizontal overflow.
- `src/MainWindow.h` holds the accelerated wheel remainder independently of the normal wheel remainder.
