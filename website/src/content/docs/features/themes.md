---
title: "テーマ"
description: "ImKitには、名前の付いた14個のプリセットと、それを調整したり、独自に作ったりする関数があります。Themeは、アプリが持つただの値で、ApplyThemeが、現在のDear ImGuiのContextに書き込みます。"
---

ImKitには、名前の付いた14個のプリセットと、それを調整したり、独自に作ったりする関数があります。`Theme`は、アプリが持つただの値で、`ApplyTheme`が、現在のDear ImGuiのContextに書き込みます。

![Galleryでテーマを選ぶと、すべての部品の配色が変わる](/imgui-modern-kit/docs-images/v4-themes-poster.png)

[操作GIFを開く](https://raw.githubusercontent.com/AokiMotohide/imgui-modern-kit/main/docs/images/v4-themes.gif)

## 内蔵のプリセット

`ThemePresets()`は、プリセットを、安定した表示順で返します。各`ThemePresetInfo`は、enumの値、保存用の小文字の安定ID（例: `"precision-dark"`）、英語の表示名、LightかDarkかの区分を持ちます。

| 区分 | プリセット | 特徴 |
| --- | --- | --- |
| Dark | `PrecisionDark` | 標準のダークテーマ。落ち着いたグレーに、青のアクセント |
| | `Graphite` | 黒に近い深いグレーに、ミントのアクセント |
| | `Midnight` | 深いネイビーに、ラベンダーブルーのアクセント |
| | `Ocean` | 暗い青緑に、シアンのアクセント |
| | `Forest` | 深い緑に、緑のアクセント |
| | `Violet` | 濃い紫に、紫のアクセント |
| | `Slate` | 青みがかったグレーの背景と面 |
| | `HighContrastDark` | 見やすさのために、コントラストを高めたもの |
| | `Classic` | `PrecisionDark`の配色に`ThemeLook::Classic`（4.1のDear ImGui形状）を組み合わせたもの |
| Light | `PrecisionLight` | 標準のライトテーマ。白と淡いグレー |
| | `WarmSand` | 砂のようなベージュに、茶色のアクセント |
| | `Rose` | 淡いピンクに、ローズのアクセント |
| | `Solar` | 暖かいクリーム色に、オリーブゴールドのアクセント |
| | `HighContrastLight` | 見やすさのために、コントラストを高めたもの |

`PrecisionLight`、`PrecisionDark`、`Classic`、`Slate`、高コントラストの2種は、手で調整した配色です。残りの8種は、背景、面、文字、アクセントの4色から、`MakeBrandTheme`で作っています。同じ関数でアプリに何ができるかの例にもなります（[自分の世界観を作る](../make-your-own-look/)を参照）。

## テーマを選び、復元する

保存するのは、enumの値ではなく、安定したIDです。復元には、`ThemePresetFromId`を使います。未知のIDや、大文字小文字が違うIDには、`std::nullopt`を返すので、代わりの扱いは、アプリが決められます。

```cpp
#include <imkit/theme.h>

// プリセットから
imkit::Theme theme = imkit::MakeTheme(imkit::ThemePreset::Forest);

// 保存したIDから。見つからなければ代わりを使う
const auto preset = imkit::ThemePresetFromId(savedPresetId)
    .value_or(imkit::ThemePreset::PrecisionDark);
imkit::Theme current = imkit::MakeTheme(preset);
```

`MakePrecisionTheme(Light/Dark)`は、ソース互換のために残してあり、同じPrecisionの値を返します。

## 調整する

```cpp
// アクセント色を変える。ボタン、フォーカスの枠、選択が連動する。
imkit::SetAccent(theme, ImVec4(1.0f, 0.5f, 0.0f, 1.0f));
```

| フィールド | 役割 |
| --- | --- |
| `semantic`、`typography`、`radius`、`stroke`、`elevation`、`opacity` | 正となる値です。これを編集し、`ResolveTheme(theme)`を呼びます。 |
| `colors`、`metrics` | `ResolveTheme`と`SetDensity`が作り直す派生値です。直接編集しても、上書きされます。 |
| `layout` | 任意の寸法の上書きです。コントロールの高さ、間隔、余白、Checkbox、Toggle、バッジ、ダイアログの比率が対象です。密度のあとに適用します。未指定の項目は、密度の値のままなので、何も設定しないテーマの見た目は変わりません。 |
| `motion`、`editor` | 必要なときに、明示的に編集します。 |

`SetAccent`は、アクセント、フォーカスの色、アクセント上の文字色、選択を更新します。任意の編集に対して、コントラストを自動で補正することはありません。

同梱のプリセットは、通常の文字を、背景、面、入力、浮いた面に対して4.5:1以上に、アクセントと破壊的操作の前景の組を4.5:1以上に保っています。補助の文字と無効の文字は説明として読まれるため、`ResolveTheme`が面とパネルの面に対して4.5:1以上へ引き上げます。独自のテーマは、`ValidateContrast`で確認してください。

### 表面とスライダーの形

| `Theme` のフィールド | テーマテキストのキー | 値 |
| --- | --- | --- |
| `surfaceStyle` | `surface.style` | `flat`（既定）: 平らな塗りと細い線。`tactile`: 縦のグラデーション、上端の光沢、影 |
| `sliderLook` | `slider.look` | `track`（既定）: レール、丸いつまみ、値の欄。`fill`: 枠全体がスライダーで、値は中に出ます |

1回の呼び出しだけ変えるには `SliderStyle::look` を使います。幅が足りない `track` のスライダーは `fill` で描きます。

### 角と文字の段

| トークン | 既定 | 決まり |
| --- | --- | --- |
| `radius.controlShare` | `.25` | `ResolveTheme`がコントロールの高さから半径を決めます。control＝高さ×割合、subtle＝その半分、overlay＝高さ×割合×1.6。0にするとピクセルの半径のままです。`CornerStyle`は`Sharp`（ピクセルの半径）、`Soft`（.25）、`Round`（.36）の3つで、カプセル形はありません |
| `typography` | caption 12、body 14、heading 16、title 22 | 見出しは本文より大きくし、区画の題が目立ちすぎないようにします |
| `layout.checkHeightScale` | 1.15 | チェックとラジオの丸を文字の高さに近づけます |

区画の境目とつまみは、どの面からも離れた`divider`の色で描き、触れると強調色になります。テーマ文書では`radius.control-share`を書きます。これを書かずにピクセルの半径を書いたときは、高さに比例した角を使いません。

## 面の役割

`ResolveTheme`は、ウィンドウの大きな領域ごとの色`Theme::zones`も作ります。隣り合う領域が、どのプリセットとブランドのテーマでも別の場所に見えるようにするためです。

| 面 | 使う場所 | 作り方 |
| --- | --- | --- |
| `Chrome` | メニューバー、工程の帯 | `semantic.crown` があればその色。なければ、暗いテーマは浮いた面をアクセントへ寄せ、明るいテーマは背景にアクセントを薄く混ぜる |
| `Panel` | 一覧、工程の一覧 | 面の色 |
| `Inspector` | 設定のパネル | パネルと同じ明るさで、色相をアクセントへ最大26°寄せ、彩度を落とす |
| `Header` | 区画の見出し行、浮いた道具の窓 | パネルから一段 |
| `Workspace` | パネルのすき間、主な表示の周り | パネルを一段暗く |
| `Monitor` | 画像の中 | ほぼ無彩色の、テーマの深い色 |
| `ChromeCanvas` | 上の帯の中のプレビューの並び | 上の帯の深い色 |

面は OKLCH の明るさで段を付けるので、どのテーマでも段が均等に見えます。隣り合う面は、少なくとも1.14:1の差を保ちます。`Panel` と `Inspector` は同じ明るさで、色相だけが違います。`onMonitor`はモニターの面で読める文字の色、`divider`は面の境の線の色です。`divider`は、分ける面に対して暗いテーマで1.3:1、明るいテーマで1.6:1以上を保ちます。ウィンドウの`Begin`の前に`PushSurfaceZone(theme, zone)`を、直後に`PopSurfaceZone()`を呼びます。自前の描画には`SurfaceZoneColor`で色を取ります。面の色を上書きするときは、`ResolveTheme`のあとに代入します。

### 窓の役割

`ResolveTheme`は、`WindowRole`ごとの色`zones.roles`も、上の面から作ります。どのプリセットとブランドのテーマにも同じ規則が効きます。

| 役割 | 使う場所 | 地 |
| --- | --- | --- |
| `Browse` | 一覧、アウトライナー | `panel` |
| `Edit` | インスペクター、プロパティ | `inspector` |
| `View` | 主な表示の周り | `workspace` |
| `Monitor` | プレビューの並び | `chromeCanvas` |

役割ごとに、`body`（地）、`emphasis`（見出しと選択行。地と1.25:1以上の差を保ち、地の色相のまま）、`label`（操作していない窓のタブの線。地の色相で、`Monitor`は上の帯の色相）があります。ウィンドウの`Begin`の前に`PushWindowRole(theme, role)`を、`End`の後に`PopWindowRole()`を呼びます。ドックのタブは`Begin`の時点の色を覚え、操作中のタブの線はアクセントになります。線は`ImGuiStyle::TabBarOverlineSize`が0より大きいときだけ描かれます。入力欄はテーマの色のままです。

Dear ImGuiは、タブの帯を窓ごとではなくドックの区画ごとに描きます。`head`はその帯の色で、地と1.25:1以上の差を保ちます。選んだタブ（地の色）が、下の窓とつながって見えます。ドックした各窓の`Begin`の直後に、戻り値にかかわらず`DockTabBand(theme, role)`を呼びます。帯の色は、いちばん左のタブの窓が決めます。その回にDear ImGuiが描いた帯を塗り替えるだけで、`ImGuiStyle`もDear ImGuiも変えません。高コントラストのテーマでは`head`に色味を付けません。

```cpp
imkit::PushWindowRole(theme, imkit::WindowRole::Edit);
const bool open = ImGui::Begin("Inspector");
imkit::DockTabBand(theme, imkit::WindowRole::Edit);
if (open) { /* ... */ }
ImGui::End();
imkit::PopWindowRole();
```

### 浮いた窓

主な表示の上に浮く道具の窓では、`Begin`の前に`PushFloatingPanel(theme)`を、`Begin`の直後に`PopFloatingPanel()`を呼びます。地は`zones.header`、縁はテーマの縁の色の1pxの細線、影は`Theme::elevation`のraisedの段に従います。hardの影は窓の外側だけに描きます。ドックした窓には影を付けません。

### 数値の書体

`TextRole::Numeric`は、本文の大きさで`fonts.numeric`（非所有。nullなら`regular`）を使います。`SliderFloatWithInput`は、`ComponentOptions::theme`に`fonts.numeric`があれば数字をその書体で描きます。nullなら何も変わりません。ほかの数値欄は`PushTextRole(theme, TextRole::Numeric)`で囲みます。

## `ApplyTheme`がすること

`ApplyTheme`は、現在のContextの`ImGuiStyle`を、`Alpha`と`FontScaleDpi`を除いて、すべて置き換えます。調整は、`ImGuiStyle`ではなく`Theme`で行ってください。`ImGuiStyle`を直接編集しても、次の`ApplyTheme`で上書きされるためです。

| 項目 | 規則 |
| --- | --- |
| スケール | `ApplyTheme(theme, scale)`は、スケール前の値からスタイルを作り直すので、繰り返し呼んでも、サイズは累積しません。範囲は50%から250%で、既定は125%です（`ThemeScaleMinimum`、`ThemeScaleDefault`、`ThemeScaleMaximum`）。モニターのDPIへの対応は、アプリの役目です。 |
| スコープ | `ThemeScope`は、ブロックの間だけテーマを適用し、終わると、前のスタイルとフォントに戻します。同じ有効なContext上で、入れ子にできます。 |
| フォント | `FontSet`は、借用ポインターを持ちます。フレームの前に、グリフをアトラスへ読み込みます。ImKitは、OSのフォントを探さず、IMEのコールバックも提供しません。 |
| 所有 | `Theme`は、コピーできる値です。ImKitは、現在のテーマの登録を持たず、ファイルも書きません。プリセットのID、または調整済みの値全体を、アプリ自身の設定に保存し、必要なときに適用し直します。 |
