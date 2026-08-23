# DEVELOPMENT.md

## 初回に一回

### Inno Setupの導入

```ps
winget install --id JRSoftware.InnoSetup --scope machine
```

以下にインストールされる：

```txt
C:\Program Files (x86)\Inno Setup 6\ISCC.exe
```

## 各種ビルド

## Debug

```ps
cmake --preset clang-debug --fresh
cmake --build build/debug
```

## Release

```ps
cmake --preset clang-release
cmake --build build/release
```

## 単体テスト

CTestで、アスペクト比を適用したリサイズプランと`sample_ratio.edg3`の読み込みを検証します。

### Debug

```ps
cmake --preset clang-debug
cmake --build build/debug
ctest --test-dir build/debug --output-on-failure
```

### Release

```ps
cmake --preset clang-release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

## Installer

ReleaseビルドのDLLを用意したあと、Inno Setupでインストーラーを作成します。

```ps
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\edge3-thumbnail.iss
```

インストーラーは `build\release\Edge3Thumbnail.dll` を参照します。
