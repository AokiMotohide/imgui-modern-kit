// Behaviour of the form and card components: keyboard reach, disabled state, narrow widths, colours and steady-state
// allocations. `imkit_form_components_test --bench` prints the CPU time of a form-heavy frame instead.
#include <imkit/components.h>
#include <imkit/widgets.h>
#include <imkit/theme.h>
#include <imgui_internal.h>
#include "../examples/gallery/allocation_probe.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif

namespace {
int failures = 0;
bool countImGui = false;
std::size_t imguiAllocations = 0;

void Check(bool ok, const char *text) {
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", text);
        ++failures;
    }
}
void *ImGuiAlloc(std::size_t size, void *) {
    if (countImGui)
        ++imguiAllocations;
    return std::malloc(size);
}
void ImGuiFree(void *p, void *) { std::free(p); }

template <class Body> void Frame(float width, Body &&body) {
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({width, 700});
    ImGui::Begin("forms", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    body();
    ImGui::End();
    ImGui::Render();
}
template <class Body> void Tap(ImGuiKey key, float width, Body &&body) {
    ImGui::GetIO().AddKeyEvent(key, true);
    Frame(width, body);
    ImGui::GetIO().AddKeyEvent(key, false);
    Frame(width, body);
    Frame(width, body);
}
template <class Body> void Click(ImVec2 at, float width, Body &&body) {
    auto &io = ImGui::GetIO();
    io.AddMousePosEvent(at.x, at.y);
    Frame(width, body);
    io.AddMouseButtonEvent(0, true);
    Frame(width, body);
    io.AddMouseButtonEvent(0, false);
    Frame(width, body);
}
void ResetInput() {
    auto &io = ImGui::GetIO();
    io.AddMousePosEvent(-100, -100);
    ImGui::NewFrame();
    ImGui::SetWindowFocus(nullptr);
    ImGui::Render();
}

void TestKeyboard() {
    ResetInput();
    int cards = 0, pills = 0;
    bool open = false;
    std::array<bool, 4> focused{};
    const auto body = [&] {
        ImGui::SetNextItemWidth(100);
        if (imkit::ChoiceCard("a", "First")) cards |= 1;
        focused[0] |= ImGui::IsItemFocused();
        if (imkit::ChoiceCard("b", "Second")) cards |= 2;
        focused[1] |= ImGui::IsItemFocused();
        if (imkit::StatusPill("pill", "Ready", imkit::StatusKind::Success)) ++pills;
        focused[2] |= ImGui::IsItemFocused();
        if (imkit::BeginCollapsibleSectionCard("card", "Advanced", &open))
            imkit::EndCollapsibleSectionCard();
    };
    Frame(400, body);
    Frame(400, body);
    for (int i = 0; i < 6 && !(cards & 1); ++i) {
        Tap(ImGuiKey_Tab, 400, body);
        if (focused[0]) Tap(ImGuiKey_Space, 400, body);
    }
    Check(focused[0] && (cards & 1), "Tab reaches a ChoiceCard and Space chooses it");
    Tap(ImGuiKey_Tab, 400, body);
    Check(focused[1], "Tab moves to the next ChoiceCard");
    Tap(ImGuiKey_Tab, 400, body);
    Tap(ImGuiKey_Space, 400, body);
    Check(focused[2] && pills == 1, "Tab reaches a StatusPill and Space presses it once");
    Tap(ImGuiKey_Tab, 400, body);
    Tap(ImGuiKey_Space, 400, body);
    Check(open, "Tab reaches a collapsible card header and Space opens it");
}

void TestDisabledAndPointer() {
    ResetInput();
    int disabled = 0, enabled = 0;
    ImVec2 a{}, b{};
    const auto center = [] {
        const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
        return ImVec2{(lo.x + hi.x) * .5f, (lo.y + hi.y) * .5f};
    };
    const auto body = [&] {
        imkit::ChoiceCardOptions off;
        off.disabled = true;
        disabled += imkit::ChoiceCard("off", "Unavailable", off);
        a = center();
        enabled += imkit::ChoiceCard("on", "Available");
        b = center();
    };
    Frame(300, body);
    Click(a, 300, body);
    Click(b, 300, body);
    Check(disabled == 0, "A disabled ChoiceCard ignores the pointer");
    Check(enabled == 1, "An enabled ChoiceCard reports one press per click");
}

void TestNarrow() {
    ResetInput();
    const imkit::ActionRowItem items[] = {{"Calibrate projector"}, {"Export settings"}, {"Discard all changes"}};
    std::array<float, 2> heights{};
    int index = 0;
    const auto row = [&] {
        ImGui::BeginGroup();
        imkit::ActionButtonRow("row", items);
        ImGui::EndGroup();
        heights[index] = ImGui::GetItemRectSize().y;
    };
    Frame(800, row);
    index = 1;
    Frame(200, row);
    Check(heights[1] > heights[0] * 1.5f, "ActionButtonRow wraps when the labels do not fit");
    Check(heights[0] < ImGui::GetFrameHeight() * 1.5f, "ActionButtonRow stays on one line when they do");

    bool value = false;
    const char *longLabel = "Synchronise every projector with the reference camera before each show";
    float right = 0, limit = 0;
    ImVec2 toggle{};
    const auto setting = [&] {
        const ImVec2 start = ImGui::GetCursorScreenPos();
        limit = start.x + ImGui::GetContentRegionAvail().x;
        imkit::SettingToggleRow(longLabel, &value);
        right = ImGui::GetItemRectMax().x;
        toggle = {limit - ImGui::GetFontSize(), start.y + ImGui::GetFrameHeight() * .5f};
    };
    Frame(220, setting);
    Check(right <= limit + 1.f, "SettingToggleRow keeps a long label inside the row");
    Click(toggle, 220, setting);
    Check(value, "SettingToggleRow keeps its switch at the right edge");

    const auto fields = [&] {
        static float number = 1.f;
        limit = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        imkit::LabeledDragFloat(longLabel, &number, .1f, 0.f, 10.f, "metres");
        right = ImGui::GetItemRectMax().x;
        imkit::KeyValueRow(longLabel, "1920 x 1080", true);
        right = std::max(right, ImGui::GetItemRectMax().x);
    };
    Frame(220, fields);
    Check(right <= limit + 1.f, "Labeled fields and KeyValueRow keep long labels inside the row");
}

void TestReadOnlyAndNames() {
    ResetInput();
    float value = .2f;
    ImVec2 at{};
    bool readOnly = true;
    const auto slider = [&] {
        ImGui::PushItemFlag(ImGuiItemFlags_ReadOnly, readOnly);
        ImGui::SetNextItemWidth(300);
        imkit::SliderFloat("##value", &value, 0.f, 1.f);
        ImGui::PopItemFlag();
        const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
        at = {lo.x + (hi.x - lo.x) * .5f, (lo.y + hi.y) * .5f};
    };
    Frame(400, slider);
    Click(at, 400, slider);
    Check(value == .2f, "A read-only slider ignores the pointer");
    readOnly = false;
    ResetInput();
    for (int i = 0; i < 40; ++i) // Long enough that the next press is not a double-click, which opens the text field.
        Frame(400, slider);
    Click(at, 400, slider);
    Check(value > .4f, "The same slider follows the pointer when it is editable");

    bool on = false;
    std::array<imkit::accessibility::SemanticNode, 8> nodes{};
    imkit::accessibility::AccessibilityFrame frame(nodes);
    frame.Begin(1);
    imkit::ComponentOptions options;
    options.accessibility = &frame;
    Frame(400, [&] { imkit::SettingToggleRow("Send picture##id", &on, nullptr, options); });
    bool named = false;
    for (const auto &node : frame.Tree().nodes)
        named |= node.role == imkit::accessibility::SemanticRole::Toggle && node.name == "Send picture";
    Check(named, "SettingToggleRow announces its switch under the row's label");
}

// The components must look the same at every UI scale: text sizes follow it once, and content stays inside the card.
void TestScale(const imkit::Theme &theme, float scale) {
    ResetInput();
    imkit::ApplyTheme(theme, scale);
    const float body = theme.metrics.bodySize * scale;
    float heading = 0, field = 0, cardRight = 0, row = 0, first = 0, second = 0, small = 0, normal = 0;
    static float number = 1.f;
    const auto body_ = [&] {
        const char *const parts[] = {"A", "B"};
        int a = 0, b = 0;
        imkit::Segmented("one", &a, parts);
        first = ImGui::GetItemRectMin().y;
        ImGui::SameLine();
        imkit::Segmented("two", &b, parts);
        second = ImGui::GetItemRectMin().y;
        cardRight = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        if (imkit::BeginSectionCard("card", nullptr)) {
            imkit::TextHeading("Heading");
            heading = ImGui::GetItemRectSize().y;
            imkit::LabeledDragFloat("Ratio", &number);
            field = ImGui::GetItemRectMax().x;
            const float top = ImGui::GetCursorScreenPos().y;
            imkit::KeyValueRow("Resolution", "3840 x 2160", true);
            row = ImGui::GetItemRectMax().y - top;
            imkit::EndSectionCard();
        }
        imkit::ComponentOptions options;
        imkit::ActionButton("Normal", imkit::ActionVariant::Secondary, {}, options);
        normal = ImGui::GetItemRectSize().y;
        options.size = imkit::ControlSize::Sm;
        imkit::ActionButton("Small", imkit::ActionVariant::Secondary, {}, options);
        small = ImGui::GetItemRectSize().y;
    };
    Frame(420 * scale, body_);
    Check(heading < body * 1.5f && heading > body, "A heading follows the UI scale once");
    Check(field <= cardRight - ImGui::GetStyle().WindowPadding.x + 1.f, "Full-width fields end at the card's padding");
    Check(row < body * 1.8f, "KeyValueRow stays on one line inside a card");
    Check(first == second, "Two Segmented controls on one line share their top edge");
    Check(small < normal, "A small button is lower than a normal one");
    imkit::ApplyTheme(theme, 1.f);
}

struct FormState {
    float a = .4f, b = 1.35f, color[4] = {.2f, .5f, .9f, 1.f};
    bool on = true, open = true;
    int combo = 0;
    char text[64] = "Main projector";
};
void DrawForm(FormState &s, const imkit::ComponentOptions &o) {
    static const char *const modes[] = {"Direct", "Blend", "Mask"};
    for (int card = 0; card < 4; ++card) {
        ImGui::PushID(card);
        if (imkit::BeginSectionCard("section", "Projection", "Lens and geometry", o)) {
            imkit::LabeledSliderFloat("Gamma", &s.a, 0.f, 1.f, "0 - 1", "%.2f", 0.f, nullptr, o);
            imkit::LabeledDragFloat("Throw ratio", &s.b, .01f, .5f, 4.f, "x", "%.3f", nullptr, o);
            imkit::LabeledInputText("Name", s.text, sizeof(s.text), nullptr, nullptr, 0, o);
            imkit::LabeledCombo("Mode", &s.combo, modes, nullptr, o);
            imkit::SettingToggleRow("Enable output", &s.on, "Sends the picture to the device", o);
            imkit::KeyValueRow("Resolution", "1920 x 1080", true, o);
            imkit::ChoiceCardOptions choice;
            choice.subtitle = "A long description that does not fit in the width of this card";
            choice.trailingText = "1.80";
            choice.components = o;
            imkit::ChoiceCard("choice", "Direct capture", choice);
            const imkit::ActionRowItem actions[] = {{"Back"}, {"Next", imkit::ActionVariant::Primary}};
            imkit::ActionButtonRow("actions", actions, o);
            imkit::AlertBanner("alert", "The value is outside the measured range.", imkit::StatusKind::Warning, nullptr, o);
            imkit::EndSectionCard();
        }
        if (imkit::BeginCollapsibleSectionCard("more", "Advanced", &s.open, "4 items", nullptr, imkit::IconId::Count, o)) {
            imkit::Checkbox("Mirror", &s.on);
            imkit::Button("Reset");
            imkit::EndCollapsibleSectionCard();
        }
        ImGui::PopID();
    }
}

void TestAllocations(const imkit::Theme &theme) {
    ResetInput();
    FormState state;
    const imkit::ComponentOptions options{&theme};
    const auto body = [&] { DrawForm(state, options); };
    for (int i = 0; i < 20; ++i)
        Frame(420, body);
    imguiAllocations = 0;
    countImGui = true;
    imkit::gallery::CountAllocations(true);
    for (int i = 0; i < 60; ++i)
        Frame(420, body);
    imkit::gallery::CountAllocations(false);
    countImGui = false;
    std::printf("steady form: %zu C++ and %zu ImGui allocations in 60 frames\n", imkit::gallery::AllocationCount(),
                imguiAllocations);
    Check(imkit::gallery::AllocationCount() == 0, "Form components allocate nothing in a steady frame");
    Check(imguiAllocations == 0, "Cards reuse their draw channels in a steady frame");
}

void Bench(const imkit::Theme &theme) {
    FormState state;
    const imkit::ComponentOptions options{&theme};
    const auto body = [&] { DrawForm(state, options); };
    for (int i = 0; i < 200; ++i)
        Frame(420, body);
    std::array<double, 3000> times{};
    for (auto &t : times) {
        const auto begin = std::chrono::steady_clock::now();
        Frame(420, body);
        t = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count();
    }
    std::sort(times.begin(), times.end());
    std::printf("form frame: median %.1f us, p95 %.1f us\n", times[times.size() / 2], times[times.size() * 95 / 100]);
}
} // namespace

int main(int argc, char **argv) {
#ifdef _MSC_VER
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
    ImGui::SetAllocatorFunctions(ImGuiAlloc, ImGuiFree);
    auto *context = ImGui::CreateContext();
    auto &io = ImGui::GetIO();
    io.DisplaySize = {1280, 720};
    io.DeltaTime = 1.f / 60.f;
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    unsigned char *pixels = nullptr;
    int width = 0, height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    const auto theme = imkit::MakeTheme(imkit::ThemePreset::Graphite);
    imkit::ApplyTheme(theme, 1.f);

    if (argc > 1 && std::strcmp(argv[1], "--bench") == 0) {
        Bench(theme);
    } else {
        TestKeyboard();
        TestDisabledAndPointer();
        TestNarrow();
        TestReadOnlyAndNames();
        TestScale(theme, 1.f);
        TestScale(theme, 1.5f);
        TestAllocations(theme);
        if (failures == 0)
            std::puts("form components: keyboard, disabled, narrow widths and steady allocations validated");
    }
    ImGui::DestroyContext(context);
    return failures == 0 ? 0 : 1;
}
