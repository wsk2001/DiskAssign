// ---------------------------------------------------------------------------
// DiskAssigner - A C++ utility for assigning drive letters or mount points.
//
// NOTE: This program automates the 'diskpart' command-line utility. Its core
// logic relies on parsing the text output of this command. This approach is
// inherently fragile and may not be compatible with all versions or language
// configurations of Windows. For a production environment, a more robust
// solution using the Windows Management Instrumentation (WMI) API would be
// preferable. This tool is provided as a best-effort implementation based on
// the user's requirements.
// ---------------------------------------------------------------------------
#include <iostream>
#include <string>
#include <vector>
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sstream>
#include <cctype>
#include <cwctype>
#include <algorithm>
#include <stdexcept>

#include "utils.h"
#include "DiskInfo.h"

// --- Function Declarations ---
void show_usage();
long long parse_size_to_bytes(const std::wstring& size_str);
std::vector<DiskInfo> parse_list_disk_output(const std::wstring& output);
std::wstring trim(const std::wstring& s);
std::wstring to_lower(std::wstring s);

// --- Helper Functions ---
std::wstring trim(const std::wstring& s) {
    const std::wstring WHITESPACE = L" \n\r\t\f\v";
    size_t first = s.find_first_not_of(WHITESPACE);
    if (std::wstring::npos == first) {
        return L"";
    }
    size_t last = s.find_last_not_of(WHITESPACE);
    return s.substr(first, (last - first + 1));
}

std::wstring to_lower(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](wchar_t c){ return std::tolower(c); });
    return s;
}

long long parse_size_to_bytes(const std::wstring& size_str) {
    std::wstringstream wss(size_str);
    long double size_val;
    std::wstring unit;

    wss >> size_val >> unit;
    unit = to_lower(unit);

    if (unit == L"kb" || unit == L"kbytes") return static_cast<long long>(size_val * 1024);
    if (unit == L"mb" || unit == L"mbytes") return static_cast<long long>(size_val * 1024 * 1024);
    if (unit == L"gb" || unit == L"gbytes") return static_cast<long long>(size_val * 1024 * 1024 * 1024);
    if (unit == L"tb" || unit == L"tbytes") return static_cast<long long>(size_val * 1024 * 1024 * 1024 * 1024);
    if (unit == L"b" || unit == L"bytes") return static_cast<long long>(size_val);

    return static_cast<long long>(size_val); // Default to bytes if no unit
}

std::vector<DiskInfo> parse_list_disk_output(const std::wstring& output) {
    std::vector<DiskInfo> disks;
    std::wstringstream wss(output);
    std::wstring line;
    bool data_section = false;

    while (std::getline(wss, line)) {
        if (line.find(L"---") != std::wstring::npos) {
            data_section = true;
            continue;
        }
        if (!data_section || line.empty()) {
            continue;
        }

        std::wstringstream line_stream(line);
        std::wstring disk_keyword, status, size_str, free_str, dyn, gpt;
        int disk_num;

        // English: Disk ###  Status      Size     Free     Dyn  Gpt
        // Korean:  디스크 ###  상태      크기     사용 가능     Dyn  Gpt
        line_stream >> disk_keyword >> disk_num >> status;

        // This parsing logic is fragile and highly dependent on the exact
        // text format of the 'list disk' command output. Changes in Windows
        // versions or system language could break this parsing.
        // A fixed-width parsing approach would be more robust.
        size_t size_pos = line.find(status) + status.length();
        std::wstring remaining = line.substr(size_pos);

        std::wstringstream remaining_ss(remaining);
        remaining_ss >> size_str;

        // The unit is often on the same token, e.g., "1024" "GB"
        std::wstring size_unit;
        remaining_ss >> size_unit;

        if (to_lower(size_unit) != L"b" && to_lower(size_unit) != L"kb" && to_lower(size_unit) != L"mb" && to_lower(size_unit) != L"gb" && to_lower(size_unit) != L"tb") {
            // Unit is part of size_str
            remaining_ss.seekg(0);
            remaining_ss >> size_str;
        } else {
            size_str += L" " + size_unit;
        }

        DiskInfo disk;
        disk.disk_number = disk_num;
        disk.status = trim(status);
        disk.size_bytes = parse_size_to_bytes(trim(size_str));
        disk.type = L""; // Will be filled later by 'detail disk'

        disks.push_back(disk);
    }
    return disks;
}

void show_usage() {
    std::wcout << L"Usage: DiskAssigner.exe --disk-size \"<size>\" --assign \"<assignment>\"" << std::endl;
    std::wcout << L"Example: DiskAssigner.exe --disk-size \"20 GB\" --assign \"letter=E\"" << std::endl;
    std::wcout << L"Example: DiskAssigner.exe --disk-size \"2048 MB\" --assign \"mount=C:\\Mount\\Disk1\"" << std::endl;
}

// --- Main Application Logic ---
int wmain(int argc, wchar_t* argv[]) {
    // Set output to handle Unicode
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stderr), _O_U16TEXT);

    std::wstring disk_size_arg;
    std::wstring assign_info_arg;

    if (argc != 5) {
        show_usage();
        return 1;
    }

    for (int i = 1; i < argc; i += 2) {
        std::wstring arg = argv[i];
        if (arg == L"--disk-size") {
            disk_size_arg = argv[i + 1];
        } else if (arg == L"--assign") {
            assign_info_arg = argv[i + 1];
        }
    }

    if (disk_size_arg.empty() || assign_info_arg.empty()) {
        show_usage();
        return 1;
    }

    // Plan Step 2: Administrator Check
    if (!is_admin()) {
        std::wcerr << L"[ERROR] Please run this program as an administrator." << std::endl;
        std::wcerr << L"[오류] 이 프로그램을 관리자 권한으로 실행해 주세요." << std::endl;
        return 1;
    }

    try {
        std::wcout << L"Searching for disks..." << std::endl;

        // Plan Step 5: Disk Discovery
        std::wstring list_disk_script = L"list disk";
        std::wstring diskpart_output = execute_diskpart(list_disk_script);
        std::wcout << L"--- diskpart output ---\n" << diskpart_output << L"\n--- end output ---" << std::endl;

        std::vector<DiskInfo> all_disks = parse_list_disk_output(diskpart_output);

        if (all_disks.empty()) {
            std::wcerr << L"[INFO] No disks found or could not parse disk list." << std::endl;
            std::wcerr << L"[정보] 디스크를 찾을 수 없거나 목록을 분석할 수 없습니다." << std::endl;
            std::wcout << diskpart_output << std::endl; // Show the raw output for debugging
            return 1;
        }

        // Plan Step 6: Filtering
        std::wcout << L"Filtering disks (removing USB/CDROM)..." << std::endl;
        std::vector<DiskInfo> filtered_disks;
        for (auto& disk : all_disks) {
            std::wstring detail_script = L"select disk " + std::to_wstring(disk.disk_number) + L"\ndetail disk";
            std::wstring detail_output = execute_diskpart(detail_script);

            // A simple parser for disk type from "detail disk" output
            std::wstringstream detail_ss(detail_output);
            std::wstring line;
            bool found_type = false;
            while (std::getline(detail_ss, line)) {
                if (line.find(L"Type") != std::wstring::npos || line.find(L"종류") != std::wstring::npos) {
                    std::wstringstream line_ss(line);
                    std::wstring type_keyword, type_value;
                    line_ss >> type_keyword >> type_value;
                    disk.type = to_lower(trim(type_value));
                    found_type = true;
                    break;
                }
            }
            if (!found_type) disk.type = L"unknown"; // Default if not found

            if (disk.type != L"usb" && disk.type != L"cdrom") {
                filtered_disks.push_back(disk);
            }
        }

        std::wcout << L"Found " << filtered_disks.size() << L" non-removable disks." << std::endl;

        // Plan Step 6: Selection
        long long target_size_bytes = parse_size_to_bytes(disk_size_arg);
        std::vector<DiskInfo> matching_disks;
        for (const auto& disk : filtered_disks) {
            // Check if sizes are within a small tolerance (e.g., 1%)
            double size_diff = std::abs(static_cast<double>(disk.size_bytes - target_size_bytes));
            if ((size_diff / target_size_bytes) < 0.01) {
                matching_disks.push_back(disk);
            }
        }

        if (matching_disks.empty()) {
            std::wcerr << L"[ERROR] No disk found with the specified size: " << disk_size_arg << std::endl;
            std::wcerr << L"[오류] 지정된 크기의 디스크를 찾을 수 없습니다: " << disk_size_arg << std::endl;
            std::wcout << L"\n--- Available Disks ---\n" << diskpart_output << std::endl;
            return 1;
        }

        int selected_disk_num = -1;
        if (matching_disks.size() == 1) {
            selected_disk_num = matching_disks[0].disk_number;
            std::wcout << L"Found 1 matching disk: Disk " << selected_disk_num << std::endl;
        } else {
            std::wcout << L"Found multiple matching disks. Please choose one:" << std::endl;
            std::wcout << L"여러 개의 일치하는 디스크를 찾았습니다. 하나를 선택해 주세요:" << std::endl;
            for (size_t i = 0; i < matching_disks.size(); ++i) {
                std::wcout << L"  " << i + 1 << L". Disk " << matching_disks[i].disk_number
                           << L" (" << matching_disks[i].status << L")" << std::endl;
            }

            int choice = -1;
            std::wcout << L"> ";
            std::cin >> choice;

            if (choice > 0 && choice <= static_cast<int>(matching_disks.size())) {
                selected_disk_num = matching_disks[choice - 1].disk_number;
            } else {
                std::wcerr << L"[ERROR] Invalid selection." << std::endl;
                std::wcerr << L"[오류] 잘못된 선택입니다." << std::endl;
                return 1;
            }
        }

        std::wcout << L"Selected Disk: " << selected_disk_num << std::endl;

        // Plan Step 7: Assignment Conflict Check
        std::wstring assign_type, assign_value;
        size_t assign_pos = assign_info_arg.find(L"=");
        if (assign_pos != std::wstring::npos) {
            assign_type = to_lower(assign_info_arg.substr(0, assign_pos));
            assign_value = assign_info_arg.substr(assign_pos + 1);
        } else {
            std::wcerr << L"[ERROR] Invalid format for --assign argument." << std::endl;
            show_usage();
            return 1;
        }

        if (assign_type != L"letter" && assign_type != L"mount") {
            std::wcerr << L"[ERROR] Invalid type in --assign argument. Must be 'letter' or 'mount'." << std::endl;
            show_usage();
            return 1;
        }

        std::wstring list_vol_output = execute_diskpart(L"list volume");
        if (list_vol_output.find(assign_value) != std::wstring::npos) {
            std::wcout << L"[WARNING] The assignment '" << assign_value << L"' is already in use." << std::endl;
            std::wcout << L"[경고] '" << assign_value << L"' 할당은 이미 사용 중입니다." << std::endl;
            std::wcout << L"Do you want to proceed? (y/n): ";
            wchar_t confirm = L'n';
            std::wcin >> confirm;
            if (towlower(confirm) != L'y') {
                std::wcout << L"Aborting." << std::endl;
                return 0;
            }
        }

        // Plan Step 10: Mount Point Directory Check
        if (assign_type == L"mount") {
            DWORD attribs = GetFileAttributesW(assign_value.c_str());
            if (attribs == INVALID_FILE_ATTRIBUTES || !(attribs & FILE_ATTRIBUTE_DIRECTORY)) {
                 std::wcerr << L"[ERROR] Mount path does not exist or is not a directory: " << assign_value << std::endl;
                 std::wcerr << L"[오류] 마운트 경로가 존재하지 않거나 디렉터리가 아닙니다: " << assign_value << std::endl;
                 return 1;
            }
        }

        // Plan Steps 8, 9, 10: Prepare disk, clear old assignments, and assign new
        std::wcout << L"Building final diskpart script..." << std::endl;
        std::wstring final_script = L"select disk " + std::to_wstring(selected_disk_num) + L"\n";
        final_script += L"online disk\n";

        // Find the primary volume on the disk to modify
        // This assumes the disk has one main volume, which is common.
        final_script += L"list volume\n"; // We need to re-list volumes to find the one on our selected disk

        std::wstring temp_output = execute_diskpart(final_script);
        std::wstringstream temp_ss(temp_output);
        std::wstring line;
        int volume_to_clear = -1;
        bool in_vol_list = false;
        while(std::getline(temp_ss, line)) {
            if (line.find(L"---") != std::wstring::npos) {
                in_vol_list = true; continue;
            }
            if (!in_vol_list) continue;

            // A very basic check: find the volume line that is associated with the selected disk
            // This is complex because 'list volume' doesn't show the disk number directly in the main table.
            // A more robust way is to select the volume and check 'detail volume'.
            // For now, we make a simplifying assumption and just select the first volume we can find on the disk.
            // This part of the logic is the most likely to fail on complex disk setups.
            // Let's find the volume by running detail disk again and parsing the volume list from there.
        }

        std::wstring detail_script = L"select disk " + std::to_wstring(selected_disk_num) + L"\ndetail disk";
        std::wstring detail_output = execute_diskpart(detail_script);
        std::wstringstream detail_ss(detail_output);
        int volume_num = -1;
        in_vol_list = false;
        // This logic assumes the first volume listed in 'detail disk' is the
        // primary, target volume for assignment. This is a simplifying
        // assumption that holds true for most simple disk configurations
        // (e.g., a single-partition data disk) but may fail on disks with
        // multiple volumes (like an OS disk).
        while(std::getline(detail_ss, line)) {
             if (line.find(L"---") != std::wstring::npos) {
                in_vol_list = true; continue;
            }
            if (!in_vol_list || line.find(L"Volume") == std::wstring::npos) continue;

            std::wstringstream line_ss(line);
            std::wstring vol_keyword;
            line_ss >> vol_keyword >> volume_num;
            break; // Select the first volume on the disk
        }

        if (volume_num != -1) {
            std::wcout << L"Found volume " << volume_num << " on disk " << selected_disk_num << std::endl;
            final_script = L"select disk " + std::to_wstring(selected_disk_num) + L"\n";
            final_script += L"online disk\n";
            final_script += L"select volume " + std::to_wstring(volume_num) + L"\n";

            // Refined removal logic: get details and remove specifically
            std::wstring vol_detail_output = execute_diskpart(L"select volume " + std::to_wstring(volume_num) + L"\ndetail volume");
            std::wstringstream vol_detail_ss(vol_detail_output);
            std::wstring line;
            bool removed = false;
            while (std::getline(vol_detail_ss, line)) {
                // Search for English or Korean keywords
                bool is_ltr = line.find(L"Ltr") != std::wstring::npos || line.find(L"문자") != std::wstring::npos;
                bool is_mount = line.find(L"Mount Point") != std::wstring::npos || line.find(L"탑재 지점") != std::wstring::npos;

                if (is_ltr && line.find(L"---") == std::wstring::npos) {
                    std::wstringstream line_ss(line);
                    std::wstring ltr_keyword, ltr_colon, existing_letter;
                    line_ss >> ltr_keyword >> ltr_colon >> existing_letter;
                    if (!existing_letter.empty()) {
                        final_script += L"remove letter=" + existing_letter + L"\n";
                        removed = true;
                        break;
                    }
                }
                if (is_mount && line.find(L"---") == std::wstring::npos) {
                    size_t colon_pos = line.find(L":");
                    if (colon_pos != std::wstring::npos) {
                         std::wstring existing_mount = trim(line.substr(colon_pos + 1));
                         if (!existing_mount.empty()) {
                            final_script += L"remove mount=\"" + existing_mount + L"\"\n";
                            removed = true;
                            break;
                         }
                    }
                }
            }

            if (removed) {
                 std::wcout << L"Found and scheduled removal of existing assignment." << std::endl;
            }

            // Add the new assignment, quoting mount paths
            if (assign_type == L"mount") {
                 final_script += L"assign " + assign_type + L"=\"" + assign_value + L"\"\n";
            } else {
                 final_script += L"assign " + assign_type + L"=" + assign_value + L"\n";
            }

        } else {
            std::wcerr << L"[ERROR] Could not find a volume on the selected disk." << std::endl;
            std::wcerr << L"[오류] 선택한 디스크에서 볼륨을 찾을 수 없습니다." << std::endl;
            return 1;
        }

        std::wcout << L"Executing final script..." << std::endl;
        std::wcout << L"--- script ---\n" << final_script << L"--------------" << std::endl;

        std::wstring final_output = execute_diskpart(final_script);

        std::wcout << L"--- diskpart output ---\n" << final_output << L"\n--- end output ---" << std::endl;

        // Plan Step 11: Verification
        std::wcout << L"Verifying assignment..." << std::endl;
        std::wstring verify_output = execute_diskpart(L"list volume");
        if (verify_output.find(assign_value) != std::wstring::npos) {
            std::wcout << L"[SUCCESS] Assignment successful." << std::endl;
            std::wcout << L"[성공] 할당에 성공했습니다." << std::endl;
        } else {
            std::wcerr << L"[ERROR] Assignment failed. Please check the diskpart output above." << std::endl;
            std::wcerr << L"[오류] 할당에 실패했습니다. 위의 diskpart 출력을 확인해 주세요." << std::endl;
        }
        std::wcout << L"\n--- Final Volume List ---\n" << verify_output << std::endl;


    } catch (const std::runtime_error& e) {
        std::cerr << "[FATAL ERROR] " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
