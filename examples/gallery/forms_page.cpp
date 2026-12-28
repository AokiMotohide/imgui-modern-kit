#include "forms_page.h"
#include "gallery_page_host.h"
#include <imkit/components.h>
#include <imkit/widgets.h>
#include <algorithm>
#include <cstdio>

namespace imkit::gallery {
namespace {
struct Source {
    const char *title, *subtitle, *trailing;
    StatusKind status;
};
constexpr std::array<Source, 4> kSources{{
    {"HDMI 1", "3840 x 2160, 60 Hz", "Live", StatusKind::Success},
    {"NDI camera", "1920 x 1080, 59.94 Hz", "Live", StatusKind::Success},
    {"Media player", "Loop, 02:14", "Paused", StatusKind::Warning},
    {"SDI 2", "No signal", "Offline", StatusKind::Error},
}};
} // namespace

void FormsPage::Show(GalleryState &host) {
    Theme &theme = HostTheme(host);
    ComponentOptions o{&theme, &HostAnimation(host)};
    const IconAtlas &icons = HostIcons(host);
    const ImGuiStyle &style = ImGui::GetStyle();

    // The three switches that change how every part on this page looks.
    const char *surfaces[] = {"Flat", "Tactile"}, *sliders[] = {"Track", "Fill"}, *sizes[] = {"Small", "Medium", "Large"};
    int surface = static_cast<int>(theme.surfaceStyle), slider = static_cast<int>(theme.sliderLook);
    if (Segmented("surface", &surface, surfaces, o))
        theme.surfaceStyle = static_cast<SurfaceStyle>(surface);
    Record(host, "forms-surface");
    ImGui::SameLine(0, style.ItemSpacing.x * 2);
    if (Segmented("slider", &slider, sliders, o))
        theme.sliderLook = static_cast<SliderLook>(slider);
    Record(host, "forms-slider");
    ImGui::SameLine(0, style.ItemSpacing.x * 2);
    Segmented("size", &size, sizes, o);
    Record(host, "forms-size");
    o.size = static_cast<ControlSize>(size);
    ImGui::Spacing();

    const float avail = ImGui::GetContentRegionAvail().x;
    const int columns = std::clamp(static_cast<int>(avail / (ImGui::GetFontSize() * 21.f)), 1, 3);
    if (!ImGui::BeginTable("forms", columns, ImGuiTableFlags_SizingStretchSame))
        return;
    ImGui::TableNextColumn();
    if (BeginSectionCard("sources", "Source", "Choose what this output shows.", o)) {
        for (int i = 0; i < static_cast<int>(kSources.size()); ++i) {
            const Source &item = kSources[static_cast<std::size_t>(i)];
            ChoiceCardOptions card;
            card.subtitle = item.subtitle;
            card.trailingText = item.trailing;
            card.dotColor = item.status == StatusKind::Success   ? theme.colors.success
                            : item.status == StatusKind::Warning ? theme.colors.warning
                                                                 : theme.colors.destructive;
            card.selected = source == i;
            card.disabled = item.status == StatusKind::Error;
            card.components = o;
            if (ChoiceCard(item.title, item.title, card))
                source = i;
            char probe[24];
            std::snprintf(probe, sizeof(probe), "forms-source-%d", i);
            Record(host, probe);
        }
        EndSectionCard();
    }
    ImGui::Spacing();
    if (source == 2)
        AlertBanner("paused", "The player is paused. The output holds the last frame.", StatusKind::Warning, "Paused", o);
    else
        AlertBanner("ready", "Signal locked. The output follows the source.", StatusKind::Success, nullptr, o);

    ImGui::TableNextColumn();
    if (BeginSectionCard("picture", "Picture", nullptr, o)) {
        LabeledInputText("Name", name.data(), name.size(), "Output name", nullptr, 0, o);
        Record(host, "forms-name");
        LabeledSliderFloat("Gamma", &gamma, 1.f, 3.f, "1.0 - 3.0", "%.2f", 0.f, nullptr, o);
        Record(host, "forms-gamma");
        LabeledSliderFloat("Edge blend", &blend, 0.f, 1.f, nullptr, "%.2f", 0.f, nullptr, o);
        Record(host, "forms-blend");
        LabeledDragFloat("Throw ratio", &throwRatio, .01f, .5f, 4.f, "x", "%.2f", "Distance divided by picture width.", o);
        Record(host, "forms-throw");
        LabeledColorEdit4("Tint", tint, ImGuiColorEditFlags_NoAlpha, nullptr, o);
        EndSectionCard();
    }
    ImGui::Spacing();
    const ActionRowItem actions[] = {{"Reset", ActionVariant::Secondary}, {"Apply", ActionVariant::Primary}};
    const int pressed = ActionButtonRow("actions", actions, o);
    Record(host, "forms-actions");
    if (pressed == 0) {
        gamma = 2.2f;
        blend = .35f;
        throwRatio = 1.35f;
    }
    applied += pressed == 1;

    ImGui::TableNextColumn();
    if (BeginCollapsibleSectionCard("output", "Output", &lensOpen, "2 options", &icons, IconId::Settings, o)) {
        SettingToggleRow("Send picture", &output, "The device shows black while this is off.", o);
        Record(host, "forms-output");
        SettingToggleRow("Lock to reference", &sync, nullptr, o);
        const char *modes[] = {"Direct", "Blend", "Mask"};
        LabeledCombo("Mode", &mode, modes, nullptr, o);
        const char *presets[] = {"Default", "Dark room", "Daylight", "Rehearsal"};
        LabeledSearchableCombo("Preset", &preset, presets, search.data(), search.size(), nullptr, o);
        EndCollapsibleSectionCard();
    }
    ImGui::Spacing();
    if (BeginCollapsibleSectionCard("details", "Details", &advancedOpen, "Read only", nullptr, IconId::Count, o)) {
        char text[32];
        KeyValueRow("Resolution", "3840 x 2160", true, o);
        std::snprintf(text, sizeof(text), "%.2f", gamma);
        KeyValueRow("Gamma", text, true, o);
        std::snprintf(text, sizeof(text), "%d", applied);
        KeyValueRow("Applied", text, true, o);
        EndCollapsibleSectionCard();
    }
    Record(host, "forms-details");
    ImGui::Spacing();
    StatusPill("state", output ? "Sending" : "Stopped", output ? StatusKind::Success : StatusKind::Neutral, o);
    ImGui::SameLine();
    StatusPill("sync", sync ? "Reference locked" : "Free run", sync ? StatusKind::Active : StatusKind::Neutral, o);
    ImGui::EndTable();
}
} // namespace imkit::gallery
