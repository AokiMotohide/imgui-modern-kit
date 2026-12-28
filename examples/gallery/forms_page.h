#pragma once
#include <array>

namespace imkit::gallery {
struct GalleryState;
// Gallery-only values for the Forms and cards page. The components never retain these.
struct FormsPage {
    int size = 1;
    int source = 0;
    float gamma = 2.2f, blend = .35f, throwRatio = 1.35f;
    bool output = true, sync = false;
    int mode = 1, preset = 0;
    std::array<char, 64> name{"Main projector"};
    std::array<char, 32> search{};
    float tint[4] = {.28f, .82f, .72f, 1.f};
    bool lensOpen = true, advancedOpen = false;
    int applied = 0;
    void Show(GalleryState &host);
};
} // namespace imkit::gallery
