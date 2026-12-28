# Third-party notices

## Inter 4.1 (optional host-loaded font asset)

- Official source: https://github.com/rsms/inter/releases/tag/v4.1
- Release archive: https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip
- Unmodified files: `extras/ttf/Inter-Regular.ttf`, `extras/ttf/Inter-SemiBold.ttf`
- Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter)
- License: SIL Open Font License 1.1. Complete original text: [Inter-OFL.txt](assets/fonts/Inter-OFL.txt).
- Font files, manifest and complete license are installed to `share/imkit/fonts` and may be copied beside a host executable with `imkit_copy_font_assets`.
- These are optional assets. The library never loads them or owns the host font atlas. The repository code license does not replace the font license.

| File | SHA256 |
|---|---|
| Inter-Regular.ttf | 40d692fce188e4471e2b3cba937be967878f631ad3ebbbdcd587687c7ebe0c82 |
| Inter-SemiBold.ttf | 78a843fade9d4612a5567302fb595b56976eb5fcebf4fea5a5912d638bafcde3 |
| Inter-OFL.txt | b3195af0fb14368d1b3b10fb9d3fe503b7163ea083859d2ee553bc74da07c320 |

## Noto Sans JP 2.004 (optional host-loaded font asset)

- Official source: https://github.com/notofonts/noto-cjk/tree/Sans2.004
- Pinned commit: `523d033d6cb47f4a80c58a35753646f5c3608a78`.
- Unmodified Japanese subset font: `Sans/SubsetOTF/JP/NotoSansJP-Regular.otf`.
- Embedded font copyright: © 2014-2021 Adobe (http://www.adobe.com/).
- Original license: repository-root `LICENSE`, saved as [NotoSansJP-OFL.txt](assets/fonts/NotoSansJP-OFL.txt); SIL Open Font License 1.1.
- Font, manifest and full license are installed as optional host assets. They are not embedded in `imkit` or loaded by the library.
- Inter remains the primary Latin source. Noto Sans JP Regular supplies missing Japanese glyphs for both body and headings; Japanese headings are not synthesized bold.

| File | SHA256 |
|---|---|
| NotoSansJP-Regular.otf | dff723ba59d57d136764a04b9b2d03205544f7cd785a711442d6d2d085ac5073 |
| NotoSansJP-OFL.txt | 88f117575237307bdd86a17ef15e21790fc9a662fe4dfb103ca1ca077f0d9982 |

## Design benchmarks (reference only; no incorporated software or assets)

The Design Gallery references general principles from the official documentation of the following projects. Their source code, CSS, screenshots, logos, icons, font assets, and example data are not incorporated. Colors, dimensions, drawing code, and geometric icons in the Gallery were authored for these proposals. The projects are not dependencies and no affiliation or endorsement is implied.

Repository license files were checked on 2026-09-09. These repository licenses are not treated as a blanket license for website content, branding, trademarks, or separately licensed assets.

| Reference | Official repository license | Use in this project |
|---|---|---|
| shadcn/ui | [MIT](https://raw.githubusercontent.com/shadcn-ui/ui/main/LICENSE.md) | Semantic color roles and action hierarchy |
| Base UI | [MIT](https://raw.githubusercontent.com/mui/base-ui/master/LICENSE) | Separation of behavior and rendering; composition |
| Radix Themes | [MIT](https://raw.githubusercontent.com/radix-ui/themes/main/LICENSE) | Consistent variants, spacing, radius, and elevation tokens |
| React Aria | [Apache-2.0](https://raw.githubusercontent.com/adobe/react-spectrum/main/LICENSE) | Distinguishing hover, press, focus, and disabled states |
| Mantine | [MIT](https://raw.githubusercontent.com/mantinedev/mantine/master/LICENSE) | Shared theme values across input and overlay families |
| imgui-knobs | [MIT](https://github.com/altschuler/imgui-knobs/blob/main/LICENSE) | Knob interaction feel (no code used) |
| ImGuizmo / ImSequencer | [MIT](https://github.com/CedricGuillemet/ImGuizmo/blob/master/LICENSE) | Sequencer interaction ideas (no code used) |
| Bitfocus Companion | [MIT (core)](https://raw.githubusercontent.com/bitfocus/companion/main/LICENSE.md) | Button grid, feedback and trigger concepts |
| Home Assistant frontend | [Apache-2.0](https://github.com/home-assistant/frontend/blob/dev/LICENSE.md) | Trigger, condition and action structure of rules |
| Node-RED | [Apache-2.0](https://github.com/node-red/node-red/blob/main/LICENSE) | Flow concepts for rules |
| Blockly | [Apache-2.0](https://github.com/RaspberryPiFoundation/blockly/blob/main/LICENSE) | Condition block concepts |
| react-awesome-query-builder | [MIT](https://github.com/ukrbublik/react-awesome-query-builder/blob/master/LICENSE.txt) | AND/OR/NOT groups and type-specific operators |
| FullCalendar (core) | [MIT](https://github.com/fullcalendar/fullcalendar/blob/main/LICENSE.md) | Month, week, day and agenda views (premium plugins are separately licensed and were not referenced) |

Functional references for the Show module (licences checked 2026-10-27, no code, screens, icons or wording incorporated): the vocabulary of commercial media-server, VJ, cue-list and DJ products (for example Resolume, disguise, Pixera, QLab, MadMapper, Ableton Live, Traktor) comes from their public manuals only; the products are not dependencies and no affiliation is implied. GPL projects (Mixxx, OBS Studio) and projects with source-available licences were not consulted for code. Recurrence follows RFC 5545, solar times follow the public NOAA approximation.

Functional references for the live surface, picture buttons and LED parts (licences checked 2026-10-28 with the GitHub API; no code, screens, icons or wording incorporated): WLED (EUPL-1.2), LedFx (GPL-3.0), xLights (GPL-3.0) and QLC+ (Apache-2.0) were read only for general feature descriptions; the GDTF/MVR specification repository and Open Stage Control show no detectable licence and were not consulted for code. Terminology about pixel mapping, DMX universes, LED wall controllers and calibration comes from the public documentation of commercial products (for example Resolume, NovaStar, Brompton, TouchOSC, Stream Deck, QLab, grandMA); the products are not dependencies and no affiliation is implied. Current-draw figures in the LED power helper are vendor datasheet values (WS2812B 60 mA, SK6812 RGBW up to 80 mA per pixel) and are only defaults the host overrides. `KelvinToRgb` uses the published Planckian-locus approximation of Kim et al. (2002) and the CIE XYZ to sRGB matrix.

For any future source or asset reuse, review the exact file's license and preserve required notices before incorporation. Current benchmark references do not add runtime or production dependencies.

## Dear ImGui

- Source: https://github.com/ocornut/imgui
- Branch: `docking` (exact revision, not a floating dependency)
- Commit: `367b2c24f399988ddafc0bb4628da0106bcc09be`
- License: MIT
- Used files: core sources, public headers, demo source, and the official GLFW/OpenGL3 backend
- Modifications: none. ImKit's public headers use only Dear ImGui's public API; a small number of internal `.cpp` implementation files include `imgui_internal.h` at the pinned upstream `docking` commit (reading the active context via `GetCurrentContext()`). The Gallery builds the upstream sources unmodified, and applications supply their own copy.
- Thanks to Omar Cornut and the Dear ImGui contributors and sponsors, whose work ImKit builds on.

The MIT License (MIT)

Copyright (c) 2014-2026 Omar Cornut

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## GLFW

- Source: https://github.com/glfw/glfw
- Release/tag: `3.5.1`
- Commit: `d9d6f0f1f967807ffade6598ea9a631ebaf37a56`
- License: zlib/libpng
- Used files: window, input, and OpenGL context support for the Gallery only

Copyright (c) 2002-2006 Marcus Geelnard

Copyright (c) 2006-2019 Camilla Löwy

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.

3. This notice may not be removed or altered from any source
   distribution.

## Generated icon assets

The original 238 icons under `assets/icons` were individually generated with the built-in
OpenAI image generation tool for this project. They are not copied from the design
reference projects mentioned above. Their prompts and source hashes accompany the
assets. These project assets are distributed under the repository MIT license.

The 42 additional design-system icons and the 32 LED and live-surface icons (Led, LedStrip, LedMatrix, LedWall, LedCabinet, Pixel, Controller, Port, Dmx, Universe, Fixture, MovingHead, Dimmer, Brightness, ColorTemperature, Gamma, RgbChannels, WhiteChannel, Power, PowerBudget, Strobe, Chase, Gradient, ColorOrder, Identify, Freeze, Flash, Scene, ImageButton, ControlSurface, Fader, Knob), plus PtzCamera, are original deterministic code drawings in
`tools/design_icons.py`, distributed under the repository MIT license. No third-party
icon shapes were imported. Seven raster levels (12–64px) are generated from the recorded sources.

## ImKit 4.3 promotional film

The motion graphics, Japanese and English captions and the synthesized score (`tools/media/music.py`) are original project assets distributed under the repository MIT license. UI footage is recorded from the native ImKit Gallery and Node Editor companion. Rasterized Inter and Noto Sans JP typography retain the licenses listed above; the film does not redistribute font binaries.

- Japanese narration: VOICEVOX:九州そら, synthesized with VOICEVOX Engine 0.27.0. The voice track is not covered by the MIT license; its use follows https://voicevox.hiroshiba.jp/term/ and https://zunko.jp/con_ongen_kiyaku.html and needs this credit.
- English narration: Kokoro-82M v1.0 (voice af_heart), Apache License 2.0, synthesized.

Speech synthesis engines and models are not part of the distribution. Media provenance is recorded in `website/public/media/provenance.json`. Reproduction scripts: `tools/media/capture.py`, `tools/media/stage.py`, `tools/media/narration.py`, `tools/media/music.py`, `tools/media/film.py` and `tools/media/verify.py`. (The 4.0 and 4.1 films used "Laserpack" under CC BY 4.0 and are superseded.)
