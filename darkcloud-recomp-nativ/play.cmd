@echo off
rem Dark Cloud starten (ps2-native-recomp, Widescreen-Patch aus mods\). Ordner: %NATIVE%
set "NATIVE=%~dp0..\..\ps2-native-recomp"
cd /d "%NATIVE%"
build\native-Dark-Cloud\ps2run.exe games\Dark-Cloud\patched\SCES_502.95 --disc games\Dark-Cloud\disc.iso --window --game-dir games\Dark-Cloud --memcard games\Dark-Cloud\Dark-Cloud.ps2 --widescreen --patches games\Dark-Cloud\patches.txt %*
