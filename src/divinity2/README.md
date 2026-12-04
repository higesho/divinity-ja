# ディヴィニティII ディベロッパーズカット 日本語化パッチのソース

Steam 版 Divinity II: Developer's Cut の日本語化パッチ（`dinput8.dll`）のソースです。

- `main.c` dinput8.dll の代わりとして読み込まれ、本物の dinput8.dll へ処理を渡す。ゲームが `DKS_Patch.dv2` を開くときに、日本語のデータへ差し替える
- `archive.c` ゲームのデータと、DLL に埋め込んだ日本語の文章から、`%TEMP%\Divinity2JP\DKS_Patch.dv2` を作る
- `d2jp.h`、`d2jp.rc` 共通の宣言とバージョン情報
- `build.sh` MSYS2 の mingw32（gcc、windres、zlib）で `dinput8.dll` を作る

日本語の文章のデータ（`jpdata.bin`）と、原作のゲームファイルは入っていません。
