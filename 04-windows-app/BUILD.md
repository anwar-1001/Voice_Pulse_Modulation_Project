# Building VoicePulse for Windows

You need the Windows SDK (for the headers and import libraries) and a C++17 compiler, e.g. MSVC from Visual Studio / Build Tools, run from a Developer Command Prompt in this folder's `src/` directory.

Compile the resource script, then the program:

```bat
rc /nologo app.rc
cl /nologo /std:c++17 /EHsc /O2 /DUNICODE /D_UNICODE VoicePulse.cpp app.res /Fe:VoicePulse-Windows.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comctl32.lib winmm.lib mfplat.lib mfreadwrite.lib mfuuid.lib shlwapi.lib ole32.lib
```

The resulting `VoicePulse-Windows.exe` is standalone on Windows 10/11.
