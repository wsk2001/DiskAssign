#pragma once

#include <string>

struct DiskInfo {
    int disk_number;
    std::wstring status;
    long long size_bytes;
    std::wstring type; // e.g., "HDD", "SSD", "Removable"
};
