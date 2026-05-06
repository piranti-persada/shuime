# Shuime

Shuime is a Windows TSF Chinese Traditional Pinyin IME written in C++.

## Current scope

- Pinyin input
- Candidate lookup from CC-CEDICT
- Popup candidate window
- COM/TSF registration through `DllRegisterServer`

## Dictionary

This repo expects the CC-CEDICT source text at:

`data/cedict_1_0_ts_utf-8_mdbg.txt`

The dictionary you attached is CC-CEDICT, which is licensed under CC BY-SA 4.0. Keep the attribution if you redistribute derived data.

## Build

Use Visual Studio or CMake on Windows. Example:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Install

After building, register the DLL with an elevated or per-user-capable `regsvr32` path:

```powershell
regsvr32 build\Release\shuime.dll
```

To unregister:

```powershell
regsvr32 /u build\Release\shuime.dll
```

## Notes

- The first version prioritizes a working IME core over a polished settings UI.
- The CC-CEDICT file is large, so the first startup after activation may take a few seconds while the dictionary is indexed in memory.
- If you want, I can add configuration, frequency ranking, phrase learning, and a better composition UI next.

