// Where the host keeps its files. Next to the exe when the exe sits beside its assets folder (a release layout), otherwise in the folder above the exe's
// (the development layout: host\build\bcr1.exe with host\assets, host\saves, host\bcr1.ini, host\game ...).
#pragma once
#include <string>
std::string bcr1_data_root();
