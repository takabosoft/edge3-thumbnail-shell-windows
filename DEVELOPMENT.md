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

## Installer

ReleaseビルドのDLLを用意したあと、Inno Setupでインストーラーを作成します。

```ps
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\edge3-thumbnail.iss
```

インストーラーは `build\release\Edge3Thumbnail.dll` を参照します。
