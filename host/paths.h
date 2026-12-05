// Where the host keeps its files.
//   bcr1_install_root(): the files a release ships (assets, shader_manifest.txt). Next to the exe when the exe sits beside its assets folder (a release
//     layout), otherwise in the folder above the exe's (the development layout: host\build\bcr1.exe with host\assets ...).
//   bcr1_data_root(): what the host writes (game, saves, bcr1.ini, screenshots, logs, the shader cache). The install root, except when RecompLauncher starts
//     the game or its setup step: then RECOMPLAUNCHER_DATA (the launcher's {data} folder), so everything the game makes stays where the launcher keeps it.
#pragma once
#include <string>
std::string bcr1_install_root();
std::string bcr1_data_root();
bool bcr1_under_launcher();   // RECOMPLAUNCHER_DATA is set
