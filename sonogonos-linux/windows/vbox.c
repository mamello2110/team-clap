// SonogonOS-VirtualBox.exe: 버추얼박스에 SonogonOS 가상 머신을 한 번에 만들어 켭니다.
//
// 관리자 권한이 필요 없고, PC의 윈도우와 부팅 설정은 건드리지 않습니다. 가상 머신 안에 윈도우를 설치하지 않아도 됩니다.
// 받은 파일들을 옮겨 적지 않고, system.vmdk라는 목록 파일로 이어 붙여 하나의 디스크처럼 보이게 합니다.
//   head.img (구역 표 + 부팅 구역) | base.squashfs | sonogon.squashfs | chrome.img | tail.img (구역 표의 사본)
// 사용자가 저장하는 곳은 data.vdi라는 두 번째 디스크이고, 쓰는 만큼만 커집니다. 처음 켤 때 boot/init이 준비합니다.
#define VBOX
#include "setup.c"
#include "esp.h"

#define VM L"50e060e0-534f-4e4f-8f4e-4f5300000001"      // 이름이 같은 다른 가상 머신을 건드리지 않도록 늘 고유 번호로 부름
#define DISK_GB 64
static WCHAR home[MAX_PATH], tool[MAX_PATH];         // 우리 폴더, VBoxManage.exe
static void at_home(WCHAR *out, const WCHAR *name) { swprintf(out, MAX_PATH, L"%ls\\%ls", home, name); }

// ---------------------------------------------------------------- 버추얼박스 부르기

static bool find_box(void)
{
    WCHAR folder[MAX_PATH] = L"";
    DWORD size = sizeof folder;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Oracle\\VirtualBox", L"InstallDir", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, folder, &size) || !folder[0])
        if (!GetEnvironmentVariableW(L"VBOX_MSI_INSTALL_PATH", folder, MAX_PATH - 20)) GetEnvironmentVariableW(L"VBOX_INSTALL_PATH", folder, MAX_PATH - 20);
    if (!folder[0]) { GetEnvironmentVariableW(L"ProgramFiles", folder, 200); wcscat(folder, L"\\Oracle\\VirtualBox"); }
    size_t n = wcslen(folder);
    swprintf(tool, MAX_PATH, L"%ls%lsVBoxManage.exe", folder, n && folder[n - 1] == '\\' ? L"" : L"\\");
    return there(tool);
}

static char said[32768];                              // 버추얼박스가 마지막에 한 말

// VBoxManage를 창 없이 실행. 실패하면 마지막에 한 말을 error_text에 남김
static bool box(const WCHAR *format, ...)
{
    WCHAR line[2048];
    int n = swprintf(line, 2048, L"\"%ls\" ", tool);
    va_list a;
    va_start(a, format);
    vswprintf(line + n, 2048 - n, format, a);
    va_end(a);
    SECURITY_ATTRIBUTES share = { sizeof share, NULL, TRUE };
    HANDLE out, in;
    if (!CreatePipe(&out, &in, &share, 0)) return bad_code(L"버추얼박스를 부르지 못했습니다.", GetLastError());
    SetHandleInformation(out, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW s = { .cb = sizeof s, .dwFlags = STARTF_USESTDHANDLES, .hStdOutput = in, .hStdError = in };
    PROCESS_INFORMATION p;
    bool made = CreateProcessW(tool, line, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &s, &p);
    DWORD code = GetLastError(), got;
    CloseHandle(in);
    if (!made) { CloseHandle(out); return bad_code(L"버추얼박스를 부르지 못했습니다.", code); }
    char b[256];
    size_t kept = 0;
    while (ReadFile(out, b, sizeof b, &got, NULL) && got) {
        size_t k = got < sizeof said - 1 - kept ? got : sizeof said - 1 - kept;
        memcpy(said + kept, b, k);
        kept += k;
    }
    said[kept] = 0;
    CloseHandle(out);
    WaitForSingleObject(p.hProcess, INFINITE);
    GetExitCodeProcess(p.hProcess, &code);
    CloseHandle(p.hProcess);
    CloseHandle(p.hThread);
    if (!code) return true;
    WCHAR wide[400] = L"";
    MultiByteToWideChar(CP_UTF8, 0, said, kept < 390 ? (int)kept : 390, wide, 399);
    return bad(L"버추얼박스가 요청을 처리하지 못했습니다.\n\n%ls", wide);
}

static bool vm_there(void) { return box(L"showvminfo " VM L" --machinereadable"); }
static bool vm_off(void)                             // 디스크를 바꾸거나 지워도 되는 상태인지
{
    if (!vm_there() || strstr(said, "VMState=\"poweroff\"") || strstr(said, "VMState=\"aborted\"")) return true;
    return bad(L"SonogonOS 가상 머신이 켜져 있거나 잠시 멈춘 상태입니다. SonogonOS 안에서 '컴퓨터 끄기'를 누른 다음 다시 해 주세요.");
}

// ---------------------------------------------------------------- 디스크 만들기

static DWORD crc32(const void *data, size_t size)
{
    DWORD c = ~0u;
    for (const BYTE *p = data; size--; p++) {
        c ^= *p;
        for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

#pragma pack(push, 1)
struct gpt { char sign[8]; DWORD version, size, crc, zero; ULONGLONG me, other, first, last; GUID disk; ULONGLONG table; DWORD count, each, table_crc; };
struct entry { GUID type, id; ULONGLONG first, last, flags; WCHAR name[36]; };
#pragma pack(pop)

static ULONGLONG sectors(ULONGLONG bytes) { return (bytes + 511) / 512; }

// 크롬 파일 뒤를 512바이트에 맞춰 채우고, 마지막 512바이트에 원래 크기를 적음
static bool make_chrome(const WCHAR *path)
{
    WCHAR deb[MAX_PATH];
    at_home(deb, L"chrome.deb");
    ULONGLONG size = size_of(deb);
    char tail[1024] = "";
    size_t pad = (512 - size % 512) % 512;
    sprintf(tail + pad, "%llu\n", size);
    HANDLE h = CreateFileW(deb, FILE_APPEND_DATA, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return bad_code(L"파일을 열지 못했습니다.", GetLastError());
    bool ok = write_all(h, tail, pad + 512);
    CloseHandle(h);
    return ok && MoveFileExW(deb, path, MOVEFILE_REPLACE_EXISTING) ? true : bad_code(L"파일을 저장하지 못했습니다.", GetLastError());
}

static bool make_disk(void)
{
    static const WCHAR *const files[] = { L"base.squashfs", L"sonogon.squashfs", L"chrome.img" };
    static const WCHAR *const names[] = { L"boot", L"sonogon-base", L"sonogon-layer", L"sonogon-chrome" };
    static const GUID efi = { 0xc12a7328, 0xf81f, 0x11d2, { 0xba, 0x4b, 0x00, 0xa0, 0xc9, 0x3e, 0xc9, 0x3b } }, linux_data = { 0x0fc63daf, 0x8483, 0x4772, { 0x8e, 0x79, 0x3d, 0x69, 0xd8, 0x47, 0x7d, 0xe4 } };
    GUID id = { 0x534f4e4f, 0x474f, 0x4e00, { 0x80, 0, 0, 0, 0, 0, 0, 0 } };
    WCHAR path[MAX_PATH];
    const ULONGLONG begin = 2048, head_size = begin * 512 + ESP_SIZE;
    char *head = VirtualAlloc(NULL, head_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE), tail[33 * 512] = "", list[1200];
    if (!head) return bad(L"메모리가 모자랍니다.");
    DWORD size, got;
    const void *form = resource(L"ESP", &size);
    if (!form || size > ESP_SIZE) return bad(L"설치 파일이 손상되었습니다.");
    memcpy(head + begin * 512, form, size);
    for (unsigned i = 0; i < BOOTS; i++) {           // 받은 부팅 파일을 정해진 자리에 넣음
        at_home(path, boots[i].name);
        HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        bool ok = !wcscmp(slots[i].name, boots[i].name) && h != INVALID_HANDLE_VALUE && ReadFile(h, head + begin * 512 + slots[i].at, (DWORD)boots[i].size, &got, NULL) && got == boots[i].size;
        CloseHandle(h);
        if (!ok) return bad(L"부팅 파일을 읽지 못했습니다. (%ls)", boots[i].name);
    }
    struct entry *e = (void *)(head + 1024);
    ULONGLONG at = begin;
    int n = sprintf(list, "# Disk DescriptorFile\nversion=1\nCID=50e06051\nparentCID=ffffffff\ncreateType=\"twoGbMaxExtentFlat\"\n\n# Extent description\nRW %llu FLAT \"head.img\" 0\n", head_size / 512);
    for (int i = 0; i < 4; i++) {
        ULONGLONG count = ESP_SIZE / 512;
        if (i) {
            at_home(path, files[i - 1]);
            count = sectors(size_of(path));
            if (!count || size_of(path) % 512) return bad(L"시스템 파일의 크기가 이상합니다. (%ls)", files[i - 1]);
            n += sprintf(list + n, "RW %llu FLAT \"%ls\" 0\n", count, files[i - 1]);
        }
        id.Data4[7] = (BYTE)(i + 1);
        e[i] = (struct entry){ .type = i ? linux_data : efi, .id = id, .first = at, .last = at + count - 1 };
        wcscpy(e[i].name, names[i]);
        at += count;
    }
    const ULONGLONG total = at + 33;
    struct gpt g = { "EFI PART", 0x10000, sizeof g, 0, 0, 1, total - 1, 34, at - 1, id, 2, 128, 128, crc32(head + 1024, 16384) };
    g.disk.Data4[7] = 0;
    g.crc = crc32(&g, sizeof g);
    memcpy(head + 512, &g, sizeof g);
    memcpy(tail, head + 1024, 16384);                // 뒤쪽 사본
    g.crc = 0; g.me = total - 1; g.other = 1; g.table = at;
    g.crc = crc32(&g, sizeof g);
    memcpy(tail + 16384, &g, sizeof g);
    BYTE *mbr = (BYTE *)head;
    DWORD span = total - 1 > 0xFFFFFFFF ? 0xFFFFFFFF : (DWORD)(total - 1), one = 1;
    memcpy(mbr + 446, "\0\0\2\0\xEE\xFF\xFF\xFF", 8);
    memcpy(mbr + 454, &one, 4);
    memcpy(mbr + 458, &span, 4);
    mbr[510] = 0x55; mbr[511] = 0xAA;
    n += sprintf(list + n, "RW 33 FLAT \"tail.img\" 0\n\n# The disk Data Base\n#DDB\n\nddb.virtualHWVersion = \"4\"\nddb.adapterType=\"ide\"\nddb.geometry.cylinders=\"16383\"\nddb.geometry.heads=\"16\"\nddb.geometry.sectors=\"63\"\n"
                           "ddb.uuid.image=\"5c9b7e10-2f6a-4b7d-9d3e-50e060e05001\"\nddb.uuid.parent=\"00000000-0000-0000-0000-000000000000\"\nddb.uuid.modification=\"00000000-0000-0000-0000-000000000000\"\nddb.uuid.parentmodification=\"00000000-0000-0000-0000-000000000000\"\n");
    at_home(path, L"head.img");
    bool ok = save(path, head, head_size);
    VirtualFree(head, 0, MEM_RELEASE);
    at_home(path, L"tail.img");
    ok = ok && save(path, tail, sizeof tail);
    at_home(path, L"system.vmdk");
    return ok && save(path, list, n);
}

// ---------------------------------------------------------------- 설치

static bool make_vm(void)
{
    WCHAR path[MAX_PATH];
    SYSTEM_INFO cpu;
    MEMORYSTATUSEX memory = { .dwLength = sizeof memory };
    GetSystemInfo(&cpu);
    GlobalMemoryStatusEx(&memory);
    int cores = cpu.dwNumberOfProcessors / 2, mb = (int)(memory.ullTotalPhys / MB / 2) / 256 * 256;
    if (cores < 2) cores = cpu.dwNumberOfProcessors > 1 ? 2 : 1;
    if (cores > 4) cores = 4;
    if (mb > 8192) mb = 8192;
    if (mb < 3072) mb = 3072;
    if (!vm_there()) {
        static const WCHAR create[] = L"createvm --name \"%ls\" --uuid " VM L" --ostype Ubuntu_64 --basefolder \"%ls\" --register";
        if ((!box(create, L"SonogonOS", home) && !box(create, L"SonogonOS (Chrome)", home))
            || !box(L"storagectl " VM L" --name SATA --add sata --controller IntelAhci --portcount 2")) return false;
    }
    if (!box(L"modifyvm " VM L" --memory %d --cpus %d --vram 128 --graphicscontroller vmsvga --firmware efi --ioapic on --rtcuseutc off --nic1 nat --mouse usbtablet --usbohci on --boot1 disk --boot2 none --boot3 none --boot4 none", mb, cores)) return false;
    if (!box(L"modifyvm " VM L" --accelerate-3d on")) box(L"modifyvm " VM L" --accelerate3d on");                  // 없으면 화면을 CPU로 그려서 느리고 애니메이션도 꺼짐
    if (!box(L"modifyvm " VM L" --audio-driver default --audio-enabled on --audio-out on --audiocontroller hda"))     // 7.x, 아래는 6.x
        box(L"modifyvm " VM L" --audio dsound --audioout on --audiocontroller hda");                                 // 소리가 안 되어도 계속
    box(L"modifyvm " VM L" --clipboard-mode bidirectional");
    const WCHAR *view = GetSystemMetrics(SM_CXSCREEN) >= 1900 ? L"1600x900" : L"1280x720";
    if (!box(L"setextradata " VM L" VBoxInternal2/EfiGraphicsResolution %ls", view)) return false;
    at_home(path, L"system.vmdk");
    if (!box(L"storageattach " VM L" --storagectl SATA --port 0 --device 0 --type hdd --medium \"%ls\"", path)) return false;
    at_home(path, L"data.vdi");
    if (!there(path) && !box(L"createmedium disk --filename \"%ls\" --size %d --format VDI", path, DISK_GB * 1024)) return false;
    return box(L"storageattach " VM L" --storagectl SATA --port 1 --device 0 --type hdd --nonrotational on --medium \"%ls\"", path);
}

static bool link_desktop(bool make)
{
    WCHAR path[MAX_PATH], exe[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, path))) return false;
    wcscat(path, L"\\SonogonOS (버추얼박스).lnk");
    if (!make) return DeleteFileW(path);
    WCHAR me[MAX_PATH];
    at_home(exe, L"SonogonOS-VirtualBox.exe");
    GetModuleFileNameW(NULL, me, MAX_PATH);
    if (_wcsicmp(me, exe)) CopyFileW(me, exe, FALSE);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IShellLinkW *link;
    IPersistFile *file;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link))) return false;
    link->lpVtbl->SetPath(link, exe);
    link->lpVtbl->SetArguments(link, L"/start");
    if (SUCCEEDED(link->lpVtbl->QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        file->lpVtbl->Save(file, path, TRUE);
        file->lpVtbl->Release(file);
    }
    link->lpVtbl->Release(link);
    return true;
}

static bool install(void)
{
    WCHAR path[MAX_PATH], deb[MAX_PATH];
    DWORD size;
    if (!vm_off()) return false;
    if (!CreateDirectoryW(home, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return bad_code(L"폴더를 만들지 못했습니다.", GetLastError());
    step(L"시스템 파일을 받는 중입니다. 다른 일을 하셔도 됩니다.");
    web = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64)", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!web) return bad_code(L"인터넷 기능을 쓸 수 없습니다.", GetLastError());
    WinHttpSetTimeouts(web, 20000, 20000, 30000, 30000);
    all_done = speed_from = speed = 0;
    all_size = base.size;
    for (unsigned i = 0; i < BOOTS; i++) all_size += boots[i].size;
    at_home(path, base.name);
    bool ok = download(path, &base);
    for (unsigned i = 0; ok && i < BOOTS; i++) {
        at_home(path, boots[i].name);
        ok = download(path, &boots[i]);
    }
    at_home(path, L"chrome.img");
    if (ok && size_of(path) < 100 * MB) {
        step(L"Google Chrome을 받는 중입니다.");
        all_done = speed_from = 0;
        all_size = 150 * MB;
        at_home(deb, L"chrome.deb");
        ok = download_chrome(deb);
        if (ok) ok = make_chrome(path);
    }
    WinHttpCloseHandle(web);
    all_done = all_size = 0;
    if (!ok) return false;

    step(L"가상 머신을 만드는 중입니다.");
    if (vm_there()) {                                // 업데이트: 시스템 디스크만 잠시 떼어 냄. 저장 디스크는 그대로
        if (!vm_off()) return false;
        box(L"storageattach " VM L" --storagectl SATA --port 0 --device 0 --type hdd --medium none");
        at_home(path, L"system.vmdk");
        box(L"closemedium disk \"%ls\"", path);
    }
    at_home(path, L"sonogon.squashfs");
    const void *data = resource(L"LAYER", &size);
    if (!data) return bad(L"설치 파일이 손상되었습니다.");
    if (!save(path, data, size) || !make_disk() || job.cancel || !make_vm()) return false;
    link_desktop(true);
    return true;
}

static void start_vm(void)
{
    if (!box(L"startvm " VM L" --type gui"))
        stop(L"가상 머신을 켜지 못했습니다", wcsstr(error_text, L"already locked") ? L"이미 켜져 있습니다. 작업 표시줄에서 SonogonOS 창을 찾아보세요." : error_text);
}

static bool remove_all(void)
{
    static const WCHAR *const files[] = { L"system.vmdk", L"head.img", L"tail.img", L"base.squashfs", L"base.squashfs.part", L"sonogon.squashfs", L"chrome.img", L"chrome.deb", L"chrome.deb.part", L"data.vdi",
                                          L"shimx64.efi", L"grubx64.efi", L"mmx64.efi", L"vmlinuz", L"SonogonOS-VirtualBox.exe" };
    WCHAR path[MAX_PATH];
    step(L"SonogonOS 가상 머신을 지우는 중입니다.");
    if (!vm_off() || (vm_there() && !box(L"unregistervm " VM L" --delete"))) return false;
    at_home(path, L"data.vdi");
    if (there(path)) box(L"closemedium disk \"%ls\"", path);
    for (unsigned i = 0; i < sizeof files / sizeof *files; i++) { at_home(path, files[i]); DeleteFileW(path); }     // 우리가 만든 파일만
    RemoveDirectoryW(home);
    link_desktop(false);
    return true;
}

static void install_flow(void)
{
    if (run_job(L"SonogonOS를 버추얼박스에 설치하고 있습니다", L"취소해도 받은 부분은 남아 있어서, 다시 실행하면 이어서 받습니다.", install)) {
        TASKDIALOG_BUTTON b[] = { { 101, L"SonogonOS 켜기" } };
        if (ask(L"설치가 끝났습니다", L"다음부터는 바탕화면의 \"SonogonOS (버추얼박스)\"를 누르면 켜집니다.", L"처음 켤 때는 준비하느라 몇 분 걸릴 수 있습니다.", NULL, b, 1, TDCBF_CLOSE_BUTTON, 101) == 101) start_vm();
    } else if (job.cancel) ask(L"설치를 멈췄습니다", L"다시 실행하면 이어서 받습니다.", NULL, TD_INFORMATION_ICON, NULL, 0, TDCBF_CLOSE_BUTTON, 0);
    else stop(L"설치하지 못했습니다", error_text);
}

// 버추얼박스가 없으면 윈도우의 공식 설치 도구(winget)로 설치하고, 안 되면 공식 홈페이지를 엶
static bool get_box(void)
{
    TASKDIALOG_BUTTON b[] = { { 101, L"버추얼박스 설치하고 계속하기\n윈도우가 허용할지 물어보면 '예'를 눌러 주세요." }, { 102, L"공식 홈페이지에서 직접 받기" } };
    int hit = ask(L"버추얼박스가 필요합니다", L"이 PC에 버추얼박스(Oracle VirtualBox)가 설치되어 있지 않습니다. 무료 프로그램이며, 설치하는 동안 인터넷이 잠깐 끊길 수 있습니다.", NULL, NULL, b, 2, TDCBF_CANCEL_BUTTON, 101);
    if (hit == 101) {
        SHELLEXECUTEINFOW s = { .cbSize = sizeof s, .fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI, .lpFile = L"winget.exe", .lpParameters = L"install --exact --id Oracle.VirtualBox --source winget", .nShow = SW_SHOWNORMAL };
        if (ShellExecuteExW(&s) && s.hProcess) {
            WaitForSingleObject(s.hProcess, INFINITE);
            CloseHandle(s.hProcess);
        }
        if (find_box()) return true;
        stop(L"버추얼박스를 설치하지 못했습니다", L"공식 홈페이지를 엽니다. 'Windows hosts'를 받아 설치한 다음 이 프로그램을 다시 실행해 주세요.");
    }
    if (hit == 101 || hit == 102) ShellExecuteW(NULL, L"open", L"https://www.virtualbox.org/wiki/Downloads", NULL, NULL, SW_SHOWNORMAL);
    return false;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE unused, PWSTR line, int show)
{
    (void)unused; (void)show;
    self = instance;
    InitializeCriticalSection(&job.lock);
    INITCOMMONCONTROLSEX all = { sizeof all, ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&all);
    CreateMutexW(NULL, FALSE, L"Local\\SonogonOS-vbox");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { stop(L"이미 실행 중입니다", L"열려 있는 SonogonOS 창을 확인해 주세요."); return 1; }
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, home))) return 1;
    wcscat(home, L"\\SonogonOS-VirtualBox");
    if (!find_box() && !get_box()) return 1;
    if (vm_there()) {
        if (wcsstr(line, L"/start")) { start_vm(); return 0; }
        TASKDIALOG_BUTTON b[] = { { 101, L"SonogonOS 켜기" }, { 102, L"고치기 또는 업데이트\nSonogonOS에 저장한 파일은 그대로 둡니다." }, { 103, L"가상 머신 제거" } };
        switch (ask(L"SonogonOS가 버추얼박스에 있습니다", L"무엇을 할까요?", NULL, NULL, b, 3, TDCBF_CANCEL_BUTTON, 101)) {
        case 101: start_vm(); break;
        case 102: install_flow(); break;
        case 103: {
            TASKDIALOG_BUTTON y[] = { { 101, L"가상 머신 제거" } };
            if (ask(L"SonogonOS 가상 머신을 제거할까요?", L"그 안에서 저장한 파일과 Chrome 로그인 정보가 모두 지워집니다. 되돌릴 수 없습니다. PC의 윈도우와 버추얼박스는 그대로 둡니다.", NULL, TD_WARNING_ICON, y, 1, TDCBF_CANCEL_BUTTON, IDCANCEL) != 101) break;
            if (run_job(L"제거하고 있습니다", NULL, remove_all)) ask(L"제거했습니다", L"다른 가상 머신은 그대로입니다.", NULL, NULL, NULL, 0, TDCBF_CLOSE_BUTTON, 0);
            else stop(L"제거하지 못했습니다", error_text);
        } }
        return 0;
    }
    MEMORYSTATUSEX memory = { .dwLength = sizeof memory };
    GlobalMemoryStatusEx(&memory);
    if (memory.ullTotalPhys < 6000 * MB) { stop(L"이 PC에는 설치할 수 없습니다", L"윈도우와 가상 머신이 함께 쓰려면 메모리(RAM)가 8GB는 필요합니다."); return 1; }
    WCHAR drive[4] = { home[0], home[1], '\\', 0 }, part[MAX_PATH], text[900];
    ULARGE_INTEGER left = { 0 };
    GetDiskFreeSpaceExW(drive, NULL, NULL, &left);
    at_home(part, L"base.squashfs.part");
    ULONGLONG have = size_of(part);
    at_home(part, L"base.squashfs");
    have += size_of(part);
    if (left.QuadPart + have < 12 * GB) { swprintf(text, 900, L"빈 공간이 12 GB 이상 필요합니다. 지금은 %llu GB가 비어 있습니다.", left.QuadPart / GB); stop(L"빈 공간이 모자랍니다", text); return 1; }
    TASKDIALOG_BUTTON b[] = { { 101, L"설치하기" } };
    if (ask(L"SonogonOS를 버추얼박스에 설치할까요?", L"가상 머신을 만들고 켜는 것까지 한 번에 합니다. 가상 머신 안에 윈도우를 설치할 필요가 없습니다.\n\n"
            L"•  우분투와 구글의 공식 서버에서 약 4.5 GB를 받습니다. 인터넷에 따라 10분에서 1시간쯤 걸립니다.\n"
            L"•  PC에서 약 5 GB를 쓰고, SonogonOS에 저장하는 만큼 늘어납니다.\n"
            L"•  이 PC의 윈도우와 부팅 설정은 바꾸지 않습니다.", L"Google Chrome은 구글의 이용 약관에 따라 설치됩니다.", NULL, b, 1, TDCBF_CANCEL_BUTTON, 101) == 101) install_flow();
    return 0;
}
