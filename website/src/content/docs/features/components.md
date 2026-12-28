---
title: "基本コンポーネント"
description: "ImKit のコンポーネントは、Dear ImGui 標準の振る舞いの上に構築された軽量な合成ウィジェットです。 編集されるデータ値、コンポーネントの寿命、および設定の永続化はすべてホストアプリケーションが所有します。"
---

ImKit のコンポーネントは、Dear ImGui 標準の振る舞いの上に構築された軽量な合成ウィジェットです。
編集されるデータ値、コンポーネントの寿命、および設定の永続化はすべてホストアプリケーションが所有します。

![素のDear ImGuiとImKitが、同じ値を左右で編集する](/imgui-modern-kit/docs-images/v4-compare-poster.png)

[操作GIFを開く](https://raw.githubusercontent.com/AokiMotohide/imgui-modern-kit/main/docs/images/v4-compare.gif)

## 完全な設定パネルの例

ホスト側の状態構造体を参照し、Dear ImGui のフレームループ内で描画する設定パネルの完全な実装例です。関数は保存リクエストを返すのみで、ファイル保存や通知キューの管理は行いません。

```cpp
#include <imkit/imkit.h>
#include <array>

struct DisplaySettings {
    bool enabled = true;
    int quality = 1;
    char qualitySearch[64]{};
    float exposure = 0.0f;
    char name[128] = "メインディスプレイ";
    bool showSavedNotice = false;
};

bool DrawDisplaySettings(DisplaySettings& settings, const imkit::Theme& theme, double now) {
    imkit::ThemeScope themeScope(theme); // 同一コンテキスト上で生成し、コンテキスト破棄前に破棄
    bool saveRequested = false;

    if (imkit::Begin("ディスプレイ設定")) {
        imkit::Toggle("有効化", &settings.enabled, {&theme});

        if (imkit::BeginSettingRow("quality", "描画品質")) {
            constexpr std::array<const char*, 3> labels{"ドラフト", "標準", "高品質"};
            imkit::SearchableCombo("##quality", &settings.quality, labels,
                                   settings.qualitySearch, sizeof(settings.qualitySearch));
            imkit::EndSettingRow();
        }

        if (imkit::BeginSettingRow("exposure", "露出補正")) {
            imkit::DragFloatWithUnit("##exposure", &settings.exposure, "EV", 0.01f, -8.0f, 8.0f);
            imkit::EndSettingRow();
        }

        imkit::InputTextWithHint("名前", "必須入力", settings.name, sizeof(settings.name));
        const bool invalidName = settings.name[0] == '\0';
        imkit::ValidationMessage("保存する前に名前を入力してください。", invalidName, imkit::ComponentOptions{&theme});

        imkit::BeginDisabled(invalidName);
        saveRequested = imkit::ActionButton("保存", imkit::ActionVariant::Primary, {}, {&theme});
        imkit::EndDisabled();

        if (settings.showSavedNotice &&
            imkit::NotificationCard({"saved", "設定を保存しました", imkit::StatusKind::Success, 0}, now, imkit::ComponentOptions{&theme})) {
            settings.showSavedNotice = false; // ホスト側で通知の消去リクエストを処理
        }
    }
    imkit::End(); // Begin が false を返した場合でも必ず End を呼ぶ
    return saveRequested;
}
```

## 主要アクションボタン

```cpp
if (imkit::ActionButton("適用", imkit::ActionVariant::Primary, {}, {&theme, &animation})) {
    SaveSettings();
}
```

次に押すべき1つの操作には`ComponentOptions::callToAction`を立てます。ボタンの末尾に矢印が付き、印が付いて描かれ始めたときに光の輪が1回広がります（動きを減らす設定では出ません）。1つの領域に1つだけにします。

ボタンが始めた処理の実行中は、`ComponentOptions::progress`（0〜1）を渡し、段階をラベルに入れます。ボタンが先頭側から塗られます。

Primary ボタンは決定領域ごとに1つ配置することを推奨します。Secondary、Ghost、Destructive（破壊的変更）、SubtleDestructive（停止などの控えめな危険操作）の各バリアントにより、標準のボタン動作セマンティクスを損なうことなくユーザーの意図を表現できます。

### ボタンの役割・角・幅

| 役割 | 種類 | 使う所 |
|---|---|---|
| 主 | `Primary` | その区画でいちばん押してほしい操作。1区画に1つまで |
| 通常 | `Secondary` | ほかの操作 |
| 切替 | `Segmented`（ボタンではない） | 複数の値から1つを選ぶ。選ばれた区切りだけを強調色で塗る |
| 道具 | `Ghost` | 内容の中の小さな道具（元に戻す、全体表示）。触れるまで枠を出さない |
| 危険 | `SubtleDestructive`（確認の中では `Destructive`） | 削除、停止 |

- ボタンの枠はすべて ImKit がなめらかな角で描きます。角は円弧で直線とつなぐのではなく、曲がり方を少しずつ変えて直線へ移ります。半径はコントロールの高さの1/4（`Radius::controlShare = .25`）で、どの密度でも同じ比になります。丸のまま残すのは、スイッチのトラックと状態のバッジだけです。どちらも押す物ではなく、状態を表す物だからです。
- 幅をラベルに合わせるとき、`ActionButtonMinimumWidth()`（文字の高さ×3）より狭くしません。
- 同じ列・同じ行に並ぶ関連の操作には、`ActionRowWidth(labels)` の幅を渡してそろえます。
- ラベルのない `IconActionButton` は正方形です。

## ブール値と未確定状態

```cpp
imkit::Toggle("有効", &enabled, {&theme, &animation});
imkit::IndeterminateCheckbox("親から継承", &state);
```

- `Toggle`: 値が変更されたときに真を返します。
- `IndeterminateCheckbox`: クリック時に `Mixed`（未確定）から `Checked`（チェック済み）へ遷移します。状態列挙値はホスト側のモデルで管理します。

## 検索と入力バリデーション

```cpp
imkit::SearchableCombo("品質", &quality, labels, search, sizeof(search), disabled);
imkit::InputTextWithHint("名前", "必須入力", name, sizeof(name));
imkit::ValidationMessage("名前は必須です", name[0] == 0, imkit::ComponentOptions{&theme});
```

検索テキストのバッファおよび選択中インデックスはホストが所有します。`ValidationMessage` は視覚的なエラーフィードバック（赤枠やツールチップ）を描画しますが、入力値自体の拒否や修正は行いません。

## 設定行と単位付き入力

```cpp
if (imkit::BeginSettingRow("exposure", "露出補正")) {
    imkit::DragFloatWithUnit("##value", &exposure, "EV", 0.01f, -8.0f, 8.0f);
    imkit::EndSettingRow();
}
```

`EndSettingRow` は、`BeginSettingRow` が `true` を返したときのみ呼び出してください。Dear ImGui ネイティブの数値精度とパース処理がそのまま維持されます。
3軸のベクトル入力には `DragVector3WithUnit("オフセット", values, "cm", 0.1f, -10.0f, 10.0f)` を使用します。幅が狭い画面では自動的に縦積みにレイアウトされます。

ラベル付きのインスペクター欄には `AxisVector3Field("position", "位置", values, "m", .01f)` を使用します。X/Y/Zの色分けと、ネイティブのドラッグ・数値の直接入力を保ち、幅が足りないときは軸を縦に積みます。編集の開始・確定・取消を受け取りたいホストは、最後の `AxisVector3Interaction*` 引数で受け取れます。`CompactIconActionButton` は、アトラスのアイコンと見えるラベルに控えめな役割色を組み合わせた、ツール群向けの小型ボタンです。アトラスと操作状態はホストが所有します。

`SliderFloatWithInput("Gain", &gain, 0.f, 1.f, "%.2f", 0.01f, &interaction)` は、スライダーと数値欄を1行に並べます。どちらで変えても同じ値で、範囲内に収め、`step` が0より大きければ `step` に揃えます。幅がおよそ160 px未満では数値欄がスライダーの下に回ります。`SliderInputInteraction` は `activated`、`changed`（ドラッグ中も立つ）、`committed`（スライダーを離した、または数値入力を確定した。値が変わった場合）、`canceled`（Esc）を返すので、ホストは途中経過と確定値を分けて送れます。

`TransferCurveEditor("falloff", series, state, options, &interaction)`（`imkit/transfer_curve.h`）は、0〜1の枠で3次ベジェの伝達曲線を編集します。`TransferCurveSeries` は、ホストが持つ `std::span<TransferCurveNode>`（絶対座標の `pos`・`in`・`out`）、色、破線フラグ、任意の表示変換（`toDisplay` / `fromDisplay` / `user`。例: y^(1/γ)）を持ちます。ドラッグは `fromDisplay` で値へ戻します。`TransferCurveState` は選択中の系列と節点（-1は無し）を持ち、ハンドルは選択中の節点にだけ出ます。節点（ハンドルも一緒に動く）かハンドルをドラッグでき、x は前後の節点の間に収まり、先頭と末尾の節点の x は動きません。ほかの曲線の近くをクリックするとその系列を選びます。キーボードフォーカス中は矢印キーで節点を0.01（Shiftで0.04）動かし、Escで節点の選択を外します。`TransferCurveInteraction` は `activated`、`changed`、`committed`、`canceled`（ドラッグ中のEscでドラッグを終えます。値はそのままなのでホストの保存値へ戻してください）、`seriesChanged`、`nodeChanged` を返します。`TransferCurveOptions::monotone` で編集のたびに全曲線を単調（減らない）に保ち、`TransferCurveClampMonotone(nodes)` で同じ処理を任意の時点で行えます。

## 入力欄とカード

ラベル付きの入力欄は、ラベルを上に、部品を下の全幅に置くため、狭いインスペクターでもラベルが切れません。カードは入力欄をまとめます。短いラベルでは足りない選択肢には `ChoiceCard` を使います。

```cpp
if (imkit::BeginSectionCard("source", "Source", "Choose what this output shows.", {&theme})) {
    imkit::ChoiceCardOptions card;
    card.subtitle = "1920 x 1080, 60 Hz";
    card.selected = source == 0;
    card.components = {&theme};
    if (imkit::ChoiceCard("hdmi", "HDMI 1", card))
        source = 0;
    imkit::LabeledInputText("Name", name, sizeof(name), "Output name");
    imkit::LabeledSliderFloat("Gamma", &gamma, 1.f, 3.f, "1.0 - 3.0");
    imkit::SettingToggleRow("Loop playback", &loop, nullptr, {&theme});
    imkit::EndSectionCard();
}
```

カードの `End` は、`Begin` が true を返したときだけ呼びます。`ComponentOptions::size` でボタンの大きさを `Sm`、`Md`、`Lg` から選びます。呼び出しの一覧は[4.3追加API](../../api/v4-3/)にあります。

## ステータス表示と通知

```cpp
imkit::StatusBadge("準備完了", imkit::StatusKind::Success, imkit::ComponentOptions{&theme});
if (imkit::NotificationCard({"saved", "保存完了", imkit::StatusKind::Success, 0}, now, imkit::ComponentOptions{&theme})) {
    dismissSavedNotice = true;
}
```

通知カードの消滅時間およびキューの削除判定はホスト側の責務です。
`NotificationCard` はユーザーが閉じる操作を行ったときに消去リクエスト（`true`）を返します。`expiresAt = 0` の場合はホストが消去するまで表示が持続します。
各関数の詳細なオーバーロード仕様は [公開API一覧](../../api/native/) を参照してください。

## 状態と操作をまとめる

```cpp
imkit::CompactActionRowOptions row;
row.statusText = streaming ? "受信中" : "停止";
row.statusKind = streaming ? imkit::StatusKind::Success : imkit::StatusKind::Neutral;
row.primaryLabel = streaming ? "停止" : "接続";
row.primaryVariant = streaming ? imkit::ActionVariant::SubtleDestructive
                               : imkit::ActionVariant::Primary;
row.settingsLabel = "設定";

switch (imkit::CompactActionRow("camera-1", row)) {
case imkit::CompactActionRowRequest::Primary: requestConnectionChange = true; break;
case imkit::CompactActionRowRequest::Settings: openSettings = true; break;
case imkit::CompactActionRowRequest::None: break;
}
```

`CompactActionRow` は状態と二つの操作を描画し、操作要求だけを返します。接続状態、コマンド実行、設定画面の寿命はホスト側で管理します。横幅が足りない場合は状態と操作を複数行に折り返します。
各操作は個別に無効化でき、無効理由はそのボタンのツールチップに表示します。`SubtleDestructive` は停止など、取り消し可能な危険操作に使います。

## Galleryで試す

Galleryの **Workspace** では、WorkspaceTabs、階層の行、インスペクターカード、`SettingToggleRow`、`DragVector3WithUnit`、`ChoiceGroup`、`CompactActionRow`を組み合わせて使う様子を見られます。返った要求で、Galleryが持つ値を更新していて、同じ形は、既存のImGuiのフレームでも使えます。各部品は[Workflow部品](../workflow/)に、宣言と寿命の規則は[3.2追加API](../../api/v3-2/)にあります。
