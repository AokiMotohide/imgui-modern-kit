#include <imkit/part_style.h>
#include <imkit/theme.h>
#include <imkit/widgets.h>
#include <imkit/components.h>
#include <imkit/native.h>
#include <cmath>
#include <cstdio>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif

namespace {
int failures = 0;

void Check(bool ok, const char *text) {
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", text);
        ++failures;
    }
}

bool Near(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

void TestParsingAndNames() {
    const ImVec4 c = imkit::Hex("#3d7eff");
    Check(Near(c.x, 0x3d / 255.f) && Near(c.y, 0x7e / 255.f) && Near(c.z, 1.f) && Near(c.w, 1.f),
          "Hex parses 6-digit hex");
    const ImVec4 ca = imkit::Hex("11223380");
    Check(Near(ca.x, 0x11 / 255.f) && Near(ca.w, 0x80 / 255.f), "Hex parses 8-digit hex without #");
    const ImVec4 bad = imkit::Hex("not-a-color");
    Check(Near(bad.x, 1.f) && Near(bad.y, 0.f) && Near(bad.z, 1.f) && Near(bad.w, 1.f),
          "Invalid Hex returns opaque magenta");

    Check(imkit::PartFromName("button") == imkit::Part::Button, "PartFromName button");
    Check(imkit::PartFromName("small-button") == imkit::Part::SmallButton, "PartFromName small-button");
    Check(!imkit::PartFromName("unknown-part").has_value(), "PartFromName rejects unknown");
    Check(imkit::PartVarFromName("thumb.size") == imkit::PartVar::ThumbSize, "PartVarFromName dotted");
    Check(imkit::PartVarFromName("thumb-size") == imkit::PartVar::ThumbSize, "PartVarFromName dashed");
    Check(imkit::PartStateFromName("hover") == imkit::PartState::Hover, "PartStateFromName hover");
    Check(imkit::PartColorFromName("mark") == imkit::PartColor::Mark, "PartColorFromName mark");
}

void TestLayerPrecedence() {
    auto theme = imkit::MakeTheme(imkit::ThemePreset::Graphite);
    theme.partOverrides.SetVar(imkit::Part::Button, imkit::PartVar::Height, 38.f);
    theme.partOverrides.SetColor(imkit::Part::Button, imkit::PartState::Hover, imkit::PartColor::Fill,
                                 imkit::Hex("#224466"));
    imkit::ApplyTheme(theme, 1.f);

    imkit::PartLayer layer = imkit::PartLayer::Default;
    Check(Near(imkit::ResolvePartVar(imkit::Part::Button, imkit::PartVar::Height, nullptr, &layer), 38.f) &&
              layer == imkit::PartLayer::Theme,
          "L1 Theme override wins over Default");

    imkit::ButtonStyle named;
    named.height = 42.f;
    named.colors.hover.fill = imkit::Hex("#336699");
    imkit::RegisterStyle("card-action", named);
    Check(imkit::IsStyleRegistered("card-action"), "RegisterStyle registers style");

    {
        imkit::StyleScope scope("card-action");
        Check(Near(imkit::ResolvePartVar(imkit::Part::Button, imkit::PartVar::Height, nullptr, &layer), 42.f) &&
                  layer == imkit::PartLayer::NamedStyle,
              "L2 StyleScope wins over Theme");

        imkit::PushPartVar(imkit::Part::Button, imkit::PartVar::Height, 46.f);
        Check(Near(imkit::ResolvePartVar(imkit::Part::Button, imkit::PartVar::Height, nullptr, &layer), 46.f) &&
                  layer == imkit::PartLayer::Pushed,
              "PushPartVar wins over StyleScope");

        imkit::ButtonStyle call;
        call.height = 50.f;
        const imkit::PartValues callVals = imkit::ToPartValues(call);
        Check(Near(imkit::ResolvePartVar(imkit::Part::Button, imkit::PartVar::Height, &callVals, &layer), 50.f) &&
                  layer == imkit::PartLayer::Call,
              "Call style wins over PushPartVar");
        imkit::PopPartVar();
    }

    Check(Near(imkit::ResolvePartVar(imkit::Part::Button, imkit::PartVar::Height, nullptr, &layer), 38.f) &&
              layer == imkit::PartLayer::Theme,
          "StyleScope pops back to Theme");
    imkit::UnregisterStyle("card-action");
    Check(!imkit::IsStyleRegistered("card-action"), "UnregisterStyle removes style");
}

void TestSmoothRectBorderGeometry() {
    const ImVec2 minimum{10.f, 10.f};
    const ImVec2 maximum{90.f, 40.f};

    ImGui::NewFrame();
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({200, 120});
    ImGui::Begin("SmoothRectGeometry", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoMove);
    ImDrawList *draw = ImGui::GetWindowDrawList();

    const auto CheckFringe = [&](float radius, float thickness, const char *text) {
        const int first = draw->VtxBuffer.Size;
        imkit::DrawSmoothRectBorder(draw, minimum, maximum, IM_COL32(255, 255, 255, 255), radius, thickness);
        bool within = draw->VtxBuffer.Size > first;
        for (int i = first; i < draw->VtxBuffer.Size; ++i) {
            const ImVec2 p = draw->VtxBuffer[i].pos;
            // AA stroke vertices can reach at most one pixel beyond the rectangle on every side.
            if (p.x < minimum.x - 1.01f || p.x > maximum.x + 1.01f || p.y < minimum.y - 1.01f ||
                p.y > maximum.y + 1.01f)
                within = false;
        }
        Check(within, text);
    };
    CheckFringe(8.f, 1.f, "Smooth rect border stays within the AA fringe (1 px)");
    CheckFringe(8.f, 1.5f, "Smooth rect border stays within the AA fringe (1.5 px)");
    CheckFringe(8.f, 2.f, "Smooth rect border stays within the AA fringe (2 px)");

    // A box whose corners meet has no straight edges; the stroke must stay an even ring, without spikes at the joins.
    for (const float size : {18.f, 27.f, 27.4f, 40.f}) {
        const ImVec2 lo{100.f, 50.f}, hi{lo.x + size, lo.y + size};
        const ImVec2 centre{lo.x + size * .5f, lo.y + size * .5f};
        const int start = draw->VtxBuffer.Size;
        imkit::DrawSmoothRectBorder(draw, lo, hi, IM_COL32(255, 255, 255, 255), size * .5f, 3.f);
        float nearest = size, farthest = 0.f;
        for (int i = start; i < draw->VtxBuffer.Size; ++i) {
            const ImVec2 p = draw->VtxBuffer[i].pos;
            const float distance = std::hypot(p.x - centre.x, p.y - centre.y);
            nearest = std::fmin(nearest, distance);
            farthest = std::fmax(farthest, distance);
        }
        Check(nearest > size * .5f - 3.f - 1.3f && farthest < size * .5f + 1.3f,
              "Smooth rect border without straight edges is an even ring");
    }

    // The square fallback relies on the closing segment for its left edge; all four sides must stroke.
    const int first = draw->VtxBuffer.Size;
    imkit::DrawSmoothRectBorder(draw, minimum, maximum, IM_COL32(255, 255, 255, 255), 0.f, 1.f);
    bool left = false, right = false, top = false, bottom = false;
    for (int i = first; i < draw->VtxBuffer.Size; ++i) {
        const ImVec2 p = draw->VtxBuffer[i].pos;
        left |= p.x < minimum.x;
        right |= p.x > maximum.x;
        top |= p.y < minimum.y;
        bottom |= p.y > maximum.y;
    }
    Check(draw->VtxBuffer.Size > first && left && right && top && bottom,
          "Square smooth rect border strokes all four edges");

    ImGui::End();
    ImGui::EndFrame();
}

void TestWidgetsAndPrimitivesSmoke() {
    auto DrawPass = [](imkit::ThemePreset preset) {
        const auto theme = imkit::MakeTheme(preset);
        imkit::ApplyTheme(theme, 1.f);
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({10, 10});
        ImGui::SetNextWindowSize({640, 480});
        if (imkit::Begin("PartStyleSmoke")) {
            static bool flag = true;
            static int radio = 0;
            static float sliderVal = 0.5f;
            static int dragVal = 12;
            static char textBuf[64] = "ImKit 4.2";
            static float col[4] = {0.2f, 0.5f, 0.9f, 1.f};
            static int comboIdx = 0;
            const char *items[] = {"One", "Two", "Three"};

            imkit::Button("Btn");
            imkit::SmallButton("Small");
            imkit::Checkbox("Chk", &flag);
            imkit::Toggle("Tog", &flag);
            imkit::RadioButton("Rad", &radio, 0);
            imkit::SliderFloat("Sld", &sliderVal, 0.f, 1.f);
            imkit::DragInt("Drg", &dragVal, 1.f, 0, 100);
            imkit::InputText("Inp", textBuf, sizeof(textBuf));
            imkit::Combo("Cmb", &comboIdx, items, 3);
            imkit::Selectable("Sel", flag);
            imkit::ColorEdit4("Col", col);
            imkit::ProgressBar(0.65f, {-1.f, 0.f}, "65%");
            if (imkit::CollapsingHeader("Hdr")) {
                if (imkit::TreeNode("Tr"))
                    imkit::TreePop();
            }
            if (imkit::BeginTabBar("##tabs")) {
                if (imkit::BeginTabItem("TabA"))
                    imkit::EndTabItem();
                imkit::EndTabBar();
            }
            imkit::SeparatorText("Sep");
            auto *draw = ImGui::GetWindowDrawList();
            imkit::DrawSmoothRect(draw, {10, 10}, {90, 40}, IM_COL32(60, 130, 240, 255), 8.f);
            imkit::DrawSmoothRectBorder(draw, {10, 10}, {90, 40}, IM_COL32(255, 255, 255, 200), 8.f, 1.5f);
            imkit::DrawDashedRect(draw, {14, 14}, {86, 36}, 6.f, IM_COL32(200, 200, 200, 180), 1.f, 4.f);
            imkit::DrawFocusRing(draw, {10, 10}, {90, 40}, 8.f, 1.f);
            imkit::DrawChevronRotated(draw, {50, 25}, 8.f, IM_COL32(255, 255, 255, 255), 0.5f);
            imkit::DrawCheckMark(draw, {50, 25}, 10.f, IM_COL32(255, 255, 255, 255), 1.8f, 0.7f);
            const auto res = imkit::Interact("custom-hit", {80, 28}, imkit::InteractFlags_Layout);
            Check(res.id != 0, "Interact allocates an item ID");
            const float anim = imkit::AnimatePart(res.id, 1.f);
            Check(anim >= 0.f && anim <= 1.f, "AnimatePart stays in 0..1");
            if (imkit::BeginSectionCard("sec", "Section", "Description", imkit::ComponentOptions{&theme})) {
                imkit::LabeledSliderFloat("Gamma", &sliderVal, 0.5f, 3.0f, "0.5 - 3.0");
                imkit::ChoiceCardOptions cardOpts;
                cardOpts.subtitle = "Direct capture";
                cardOpts.trailingText = "1.80";
                cardOpts.dotColor = {0.3f, 0.7f, 1.0f, 1.0f};
                cardOpts.selected = true;
                cardOpts.components = imkit::ComponentOptions{&theme};
                imkit::ChoiceCard("pj0", "PJ0", cardOpts);
                const imkit::ActionRowItem rowItems[] = {{"Back"}, {"Next", imkit::ActionVariant::Primary}};
                imkit::ActionButtonRow("row", rowItems, imkit::ComponentOptions{&theme});

                // Nested SectionCard + BeginTable safety, typography helpers, ControlSize, and new form widgets.
                imkit::SectionHeader("Header", "Subtitle");
                imkit::TextTitle("Title");
                imkit::TextHeading("Heading");
                imkit::TextLabel("Label");
                imkit::TextCaption("Caption");
                imkit::KeyValueRow("Resolution", "1920 x 1080", true);
                imkit::StatusPill("pill", "OK", imkit::StatusKind::Success);
                imkit::SettingToggleRow("Enable", &flag, "Hint text");
                imkit::LabeledCombo("Choice", &comboIdx, items, "Combo hint");

                imkit::ComponentOptions smOpts{&theme};
                smOpts.size = imkit::ControlSize::Sm;
                imkit::ActionButton("SmBtn", imkit::ActionVariant::Secondary, {}, smOpts);
                const float smH = ImGui::GetItemRectSize().y;

                imkit::ComponentOptions mdOpts{&theme};
                mdOpts.size = imkit::ControlSize::Md;
                imkit::ActionButton("MdBtn", imkit::ActionVariant::Secondary, {}, mdOpts);
                const float mdH = ImGui::GetItemRectSize().y;

                imkit::ComponentOptions lgOpts{&theme};
                lgOpts.size = imkit::ControlSize::Lg;
                imkit::ActionButton("LgBtn", imkit::ActionVariant::Primary, {}, lgOpts);
                const float lgH = ImGui::GetItemRectSize().y;
                Check(smH < mdH && mdH < lgH, "ControlSize Sm < Md < Lg");

                // New Flat form controls, Icon-integrated buttons, CollapsibleSectionCard, and AlertBanner
                static float dragFloatVal = 1.35f;
                static char inputBuf[64] = "Main";
                static char searchBuf[32] = "";
                imkit::LabeledDragFloat("Throw Ratio", &dragFloatVal, 0.01f, 0.5f, 4.0f, "x", "%.3f", "Optical range", imkit::ComponentOptions{&theme});
                imkit::LabeledInputText("Name", inputBuf, sizeof(inputBuf), "Enter name", "Display label", 0, imkit::ComponentOptions{&theme});
                imkit::LabeledColorEdit4("Tint", col, 0, nullptr, imkit::ComponentOptions{&theme});
                imkit::LabeledSearchableCombo("Preset", &comboIdx, items, searchBuf, sizeof(searchBuf), "Filter presets", imkit::ComponentOptions{&theme});

                imkit::IconAtlas btnIcons;
                for (int px : imkit::IconPixelSizes)
                    btnIcons.SetTexture(px, ImTextureRef(static_cast<ImTextureID>(1)));
                imkit::ActionButton("IconSm", &btnIcons, imkit::IconId::Add, imkit::ActionVariant::Primary, {}, smOpts);
                const float iconSmH = ImGui::GetItemRectSize().y;
                imkit::ActionButton("IconMd", &btnIcons, imkit::IconId::Add, imkit::ActionVariant::Secondary, {}, mdOpts);
                const float iconMdH = ImGui::GetItemRectSize().y;
                imkit::ActionButton("IconLg", &btnIcons, imkit::IconId::Add, imkit::ActionVariant::Primary, {}, lgOpts);
                const float iconLgH = ImGui::GetItemRectSize().y;
                Check(iconSmH < iconMdH && iconMdH < iconLgH, "Icon ActionButton ControlSize Sm < Md < Lg");
                imkit::CompactIconButton("compact-add", btnIcons, imkit::IconId::Add, "Add", imkit::ActionVariant::Ghost, smOpts);

                static bool collOpenClosed = false;
                if (imkit::BeginCollapsibleSectionCard("coll-closed", "Closed Card", &collOpenClosed, "Subtitle", &btnIcons, imkit::IconId::Settings, imkit::ComponentOptions{&theme})) {
                    Check(false, "Closed CollapsibleSectionCard must return false");
                    imkit::EndCollapsibleSectionCard();
                }
                static bool collOpenOpen = true;
                if (imkit::BeginCollapsibleSectionCard("coll-open", "Open Card", &collOpenOpen, "Subtitle", &btnIcons, imkit::IconId::Settings, imkit::ComponentOptions{&theme})) {
                    imkit::TextCaption("Inside collapsible card", imkit::ComponentOptions{&theme});
                    imkit::EndCollapsibleSectionCard();
                }

                imkit::AlertBanner("alert-warn", "Out of range", imkit::StatusKind::Warning, "Warning", imkit::ComponentOptions{&theme});
                imkit::AlertBanner("alert-err", "Failed", imkit::StatusKind::Error, nullptr, imkit::ComponentOptions{&theme});
                imkit::AlertBanner("alert-ok", "Ready", imkit::StatusKind::Success, nullptr, imkit::ComponentOptions{&theme});

                if (imkit::BeginSectionCard("nested-sec", "Nested", nullptr, imkit::ComponentOptions{&theme})) {
                    if (ImGui::BeginTable("##nested-tbl", 2)) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        imkit::TextLabel("A");
                        ImGui::TableSetColumnIndex(1);
                        imkit::TextCaption("B");
                        ImGui::EndTable();
                    }
                    imkit::EndSectionCard();
                }
                imkit::EndSectionCard();
            }
        }
        imkit::End();
        auto mutableTheme = theme;
        bool editorOpen = true;
        imkit::ShowStyleEditor(&mutableTheme, &editorOpen);
        ImGui::EndFrame();
    };

    DrawPass(imkit::ThemePreset::Graphite);
    DrawPass(imkit::ThemePreset::Classic);
}
} // namespace

int main() {
#ifdef _MSC_VER
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
    auto *context = ImGui::CreateContext();
    auto &io = ImGui::GetIO();
    io.DisplaySize = {1280, 720};
    io.DeltaTime = 1.f / 60.f;
    io.IniFilename = nullptr;
    unsigned char *pixels = nullptr;
    int width = 0, height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

    TestParsingAndNames();
    TestLayerPrecedence();
    TestSmoothRectBorderGeometry();
    TestWidgetsAndPrimitivesSmoke();

    ImGui::DestroyContext(context);
    if (failures == 0)
        std::puts("part_style parsing, layer precedence, 22-part modern/classic smoke, L4 primitives validated");
    return failures == 0 ? 0 : 1;
}
