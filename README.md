# HotbarKeyLabels

HotbarKeyLabels is a LeviLamina client mod that shows a short label in the top-left corner of each HUD hotbar slot. It reads the key bound to that slot from the game's own keybind settings. Unbound slots have no label, and binding changes normally appear within a second.

## Requirements

Tested configuration: Minecraft Bedrock **1.26.60.05** + LeviLamina **26.60.7** client on Windows x64. Labels were checked in-game on the HUD with this configuration; other versions are untested.

## Install

Extract the `HotbarKeyLabels` folder from the release ZIP into your game instance's `mods` folder. The result should be `mods/HotbarKeyLabels/` with `HotbarKeyLabels.dll` and `manifest.json` inside.

The repository also ships a `tooth.json`, so it can be installed as the lip package `github.com/sh-ayu/HotbarKeyLabels` where lip / LeviLauncher package installation is available.

## Build

Use Windows x64, xmake 3.0 or later, Visual Studio Build Tools with the C++ x64 tools, and LLVM (`clang-cl`). Have a LeviLamina `v26.60.7` source checkout and the matching client `LeviLamina.dll` available. In an x64 Developer PowerShell, from the project directory:

```powershell
.\tools\gen-lib.ps1 -DllPath "C:\path\to\LeviLamina.dll"
xmake f -m release --with_mod=y --ll_sdk=fallback --ll_src="C:/path/to/LeviLamina-26.60.7" -y
xmake build hotbarlabels_tests
xmake run hotbarlabels_tests
xmake build HotbarKeyLabels
```

`--ll_src` points to the LeviLamina source checkout for headers. The script uses `dumpbin.exe` and `lib.exe` to generate the local import library `sdk/LeviLamina.lib`, which is not tracked or shipped. The mod output is in `bin/HotbarKeyLabels/`. The unit tests do not depend on LeviLamina and can also be built with `--with_mod=n`.

## Limitations

- Labels appear only on the HUD, not on inventory or other container screens. They are hidden when you hide the HUD with F1.
- Keyboard layout type 0 is the supported layout. Only the first key bound to each slot is shown.
- Labels use shortened English key names rather than the game's localized names.

## Safety

Client-only and read-only: the mod reads keybinds and draws text without changing game settings or gameplay state. It does not send, receive, or modify packets.

## Credits

Unofficial Bedrock port inspired by the Java mod Hotbar Keybinds by FourFaces (https://www.curseforge.com/minecraft/mc-mods/hotbar-keybinds). Not affiliated with or endorsed by the original author. No code or assets from the original mod are included.

## 日本語

HotbarKeyLabels は LeviLamina のクライアント用 MOD です。ゲームのキー割り当て設定を読み取り、HUD のホットバー各スロットの左上に、割り当てられたキーの短いラベルを表示します。未割り当てのスロットには表示されず、キーの変更は通常 1 秒以内に反映されます。

### 動作環境

動作確認済みの構成は Windows x64 の Minecraft Bedrock **1.26.60.05** + LeviLamina **26.60.7** クライアントです。この構成で HUD 上の表示をゲーム内で確認しました。他のバージョンは未確認です。

### インストール

リリース ZIP 内の `HotbarKeyLabels` フォルダを、ゲームインスタンスの `mods` フォルダに展開します。`mods/HotbarKeyLabels/` に `HotbarKeyLabels.dll` と `manifest.json` が入っていれば完了です。

リポジトリには `tooth.json` も含まれているため、lip / LeviLauncher のパッケージインストールが使える環境では、lip パッケージ `github.com/sh-ayu/HotbarKeyLabels` としてインストールすることもできます。

### ビルド

Windows x64、xmake 3.0 以降、Visual Studio Build Tools の C++ x64 ツール、LLVM (`clang-cl`) が必要です。LeviLamina `v26.60.7` のソースと同バージョンのクライアント用 `LeviLamina.dll` を用意し、x64 Developer PowerShell でプロジェクトフォルダを開いて上記のビルドコマンドを実行してください。`--ll_src` にソースのパスを指定します。スクリプトが生成する `sdk/LeviLamina.lib` はバージョン管理や配布には含みません。ビルド結果は `bin/HotbarKeyLabels/` に出力されます。

### 制限事項

- 表示は HUD のみです。インベントリやチェストなどのコンテナ画面には表示されません。F1 で HUD を隠すと、ラベルも非表示になります。
- 対応するキーボードレイアウトはタイプ 0 です。各スロットの最初の割り当てキーだけを表示します。
- ラベルには短縮した英語のキー名を使います。ゲームのローカライズ済みキー名は使いません。

### 安全性

クライアント側でキー割り当てを読み取って文字を描画するだけで、設定やゲームの状態は変更しません。パケットの送受信や改変は行いません。

### クレジット

FourFaces による Java 版 MOD [Hotbar Keybinds](https://www.curseforge.com/minecraft/mc-mods/hotbar-keybinds) に着想を得た非公式の Bedrock 版移植です。原作者との提携や承認はなく、元の MOD のコードやアセットは含んでいません。
