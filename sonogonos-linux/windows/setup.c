// SonogonOS.exe: USB 없이 윈도우 PC에 SonogonOS(리눅스)를 설치합니다.
//
// 하는 일
//   1. C 드라이브(또는 다른 내장 드라이브)에 SonogonOS 폴더를 만들고 시스템 파일을 넣음
//   2. 윈도우가 이미 쓰고 있는 EFI 구역에 \EFI\SonogonOS 폴더(약 32MB)와 \boot\grub\grub.cfg를 넣음
//   3. 메인보드의 부팅 목록 맨 뒤에 SonogonOS를 추가함
//   4. "SonogonOS로 다시 시작"을 누를 때만, 다음 한 번의 부팅을 SonogonOS로 정함 (BootNext)
// 하지 않는 일
//   파티션 나누기, 포맷, 윈도우 부팅 설정(BCD) 바꾸기. 메인보드의 부팅 순서 맨 앞에 선택 화면을 두고, 윈도우 항목은 그 뒤에 그대로 둡니다.
//
// 시스템 파일은 우분투 공식 서버의 Kubuntu 설치 이미지에서 필요한 부분만, 크롬은 구글 공식 서버에서 받습니다.
#include <windows.h>
#include <aclapi.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <sddl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winhttp.h>
#include <winioctl.h>

#ifdef TEST                                          // 시험용: 서버와 EFI 구역, 부팅 항목을 흉내 냄
#include "test/test.h"
#else
#define ISO_HOST L"cdimage.ubuntu.com"
#define ISO_PATH L"/kubuntu/releases/26.04/release/kubuntu-26.04.1-desktop-amd64.iso"
#define CHROME_HOST L"dl.google.com"
#define CHROME_PATH L"/linux/direct/google-chrome-stable_current_amd64.deb"
#define HTTP_PORT INTERNET_DEFAULT_HTTPS_PORT
#define HTTP_FLAGS WINHTTP_FLAG_SECURE
#endif

#define GB (1024ULL * 1024 * 1024)
#define MB (1024ULL * 1024)
#define TITLE L"SonogonOS"
#ifndef VBOX
#define EMPTY_MARK "SONOGON-EMPTY-01"               // 새 저장 공간의 앞뒤에 적는 표시. boot/init이 보고 처음 한 번만 준비함
// 전원을 켤 때 나오는 선택 화면의 파일. 자료 이름은 MENU_ 뒤에 확장자를 뺀 대문자
static const WCHAR *const MENU[] = { L"theme.txt", L"name.png", L"hint.png", L"windows.png", L"sonogonos.png",
    L"item_nw.png", L"item_n.png", L"item_ne.png", L"item_w.png", L"item_c.png", L"item_e.png", L"item_sw.png", L"item_s.png", L"item_se.png",
    L"pick_nw.png", L"pick_n.png", L"pick_ne.png", L"pick_w.png", L"pick_c.png", L"pick_e.png", L"pick_sw.png", L"pick_s.png", L"pick_se.png" };
#define MENUS (sizeof MENU / sizeof *MENU)
static const char OURS[] = "# SonogonOS";           // 우리가 만든 grub.cfg인지 알아보는 첫 줄
#endif

// 우분투 이미지 안에서의 위치. 내용이 바뀌면 sha256이 달라져서 설치하지 않음
struct piece { const WCHAR *name; ULONGLONG at, size; const char *sha; };
#ifndef PIECES
static const struct piece base = { L"base.squashfs", 4700ULL * 2048, 4381224960ULL, "a03245935d78ef2fe755d504e6a4000d14100193dd4724150d8bdf340d0d05f7" };
static const struct piece boots[] = {
    { L"shimx64.efi", 2198914ULL * 2048, 966768, "4c89145e958cf592a6f16552eadf112ef2c1c525e2435c2761e6a99fa88188b3" },
    { L"grubx64.efi", 2199387ULL * 2048, 2398088, "dc505a15c1bd97878eede212a052a1bfb2f610176a5401a3679877c536fdcd62" },
    { L"mmx64.efi", 2200558ULL * 2048, 856280, "5f9fc41db3dfe3b581fc20cae696af82c5ca21e96071ec9c4c28ee4a15f989d8" },
    { L"vmlinuz", 2190406ULL * 2048, 17295752, "0ad39b13e289e1a5cf806d14541ac8f221eefe849017f5915e0846917ed67785" },
};
#endif
#define BOOTS (sizeof boots / sizeof *boots)

static HINSTANCE self;
static WCHAR error_text[600];                        // 마지막 실패의 이유

static bool bad(const WCHAR *format, ...)
{
    va_list a;
    va_start(a, format);
    vswprintf(error_text, 600, format, a);
    va_end(a);
    return false;
}

static bool bad_code(const WCHAR *what, DWORD code)
{
    WCHAR why[300] = L"";
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code, 0, why, 300, NULL);
    return bad(L"%ls\n%ls(오류 %lu)", what, why, code);
}

// ---------------------------------------------------------------- 대화 상자

static int ask(const WCHAR *head, const WCHAR *body, const WCHAR *foot, PCWSTR icon, const TASKDIALOG_BUTTON *links, int n, DWORD common, int preset)
{
    TASKDIALOGCONFIG c = {
        .cbSize = sizeof c, .hInstance = self, .dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (n ? TDF_USE_COMMAND_LINKS : 0) | TDF_SIZE_TO_CONTENT,
        .dwCommonButtons = common, .pszWindowTitle = TITLE, .pszMainInstruction = head, .pszContent = body,
        .cButtons = n, .pButtons = links, .nDefaultButton = preset, .pszFooter = foot,
    };
    c.pszMainIcon = icon ? icon : MAKEINTRESOURCEW(1);
    if (foot) c.pszFooterIcon = TD_INFORMATION_ICON;
    int hit = IDCANCEL;
    if (FAILED(TaskDialogIndirect(&c, &hit, NULL, NULL))) return IDCANCEL;
    return hit;
}

static void stop(const WCHAR *head, const WCHAR *body)
{
    ask(head, body, NULL, TD_WARNING_ICON, NULL, 0, TDCBF_CLOSE_BUTTON, 0);
}

// ---------------------------------------------------------------- 이 PC 살펴보기

struct place {
    WCHAR root[4];                                   // L"C:\\"
    ULONGLONG serial, left;                          // NTFS 일련번호, 남은 공간
    bool plain, locked, internal;                    // 쓸 수 있는 NTFS / BitLocker로 암호화됨 / 내장 디스크
};
struct esp {
    WCHAR root[80];                                  // L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume1\\"
    DWORD number;
    ULONGLONG start, length, left;                   // start, length는 섹터 단위
    GUID id;
};

#ifndef VBOX                                         // 여기부터 버추얼박스용(vbox.c)에서는 쓰지 않는 부분
static bool privilege(const WCHAR *name)
{
    HANDLE t;
    TOKEN_PRIVILEGES p = { .PrivilegeCount = 1, .Privileges = { { .Attributes = SE_PRIVILEGE_ENABLED } } };
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return false;
    bool ok = LookupPrivilegeValueW(NULL, name, &p.Privileges[0].Luid) && AdjustTokenPrivileges(t, FALSE, &p, 0, NULL, NULL) && GetLastError() == ERROR_SUCCESS;
    CloseHandle(t);
    return ok;
}

#ifndef TEST
static bool is_uefi(void)
{
    FIRMWARE_TYPE type = FirmwareTypeUnknown;
    return GetFirmwareType(&type) && type == FirmwareTypeUefi;
}

static bool is_x64(void)
{
    BOOL (WINAPI *get)(HANDLE, USHORT *, USHORT *) = (void *)GetProcAddress(GetModuleHandleW(L"kernel32"), "IsWow64Process2");
    USHORT process = 0, native = IMAGE_FILE_MACHINE_AMD64;
    if (get) get(GetCurrentProcess(), &process, &native);
    return native == IMAGE_FILE_MACHINE_AMD64;
}

// 드라이브가 놓인 디스크의 첫 섹터를 직접 읽어서, 정말 암호화되지 않은 NTFS인지 확인함
static void look(struct place *p)
{
    WCHAR path[64];
    swprintf(path, 64, L"\\\\.\\%c:", p->root[0]);
    HANDLE v = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (v == INVALID_HANDLE_VALUE) return;
    NTFS_VOLUME_DATA_BUFFER ntfs = { 0 };
    VOLUME_DISK_EXTENTS where = { 0 };
    DWORD got;
    bool ok = DeviceIoControl(v, FSCTL_GET_NTFS_VOLUME_DATA, NULL, 0, &ntfs, sizeof ntfs, &got, NULL)
           && DeviceIoControl(v, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0, &where, sizeof where, &got, NULL) && where.NumberOfDiskExtents == 1;
    CloseHandle(v);
    if (!ok) return;
    p->serial = ntfs.VolumeSerialNumber.QuadPart;

    swprintf(path, 64, L"\\\\.\\PhysicalDrive%lu", where.Extents[0].DiskNumber);
    HANDLE d = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (d == INVALID_HANDLE_VALUE) return;
    STORAGE_PROPERTY_QUERY q = { .PropertyId = StorageDeviceProperty, .QueryType = PropertyStandardQuery };
    union { STORAGE_DEVICE_DESCRIPTOR d; char room[1024]; } about;
    if (DeviceIoControl(d, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof q, &about, sizeof about, &got, NULL))
        p->internal = !about.d.RemovableMedia && about.d.BusType != BusTypeUsb && about.d.BusType != BusType1394 && about.d.BusType != BusTypeSpaces && about.d.BusType != BusTypeiScsi;
    char *first = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (first && SetFilePointerEx(d, where.Extents[0].StartingOffset, NULL, FILE_BEGIN) && ReadFile(d, first, 4096, &got, NULL) && got == 4096) {
        ULONGLONG serial;
        memcpy(&serial, first + 0x48, 8);
        p->plain = !memcmp(first + 3, "NTFS    ", 8) && serial == p->serial;
        p->locked = !memcmp(first + 3, "-FVE-FS-", 8);
    }
    if (first) VirtualFree(first, 0, MEM_RELEASE);
    CloseHandle(d);
}

static WCHAR letter[3] = L" :";
static void drop_letter(void) { if (letter[0] != ' ') DefineDosDeviceW(DDD_REMOVE_DEFINITION | DDD_NO_BROADCAST_SYSTEM, letter, NULL); }

// 윈도우가 부팅에 쓰는 EFI 구역
static bool find_esp(struct esp *e)
{
    static const GUID type = { 0xc12a7328, 0xf81f, 0x11d2, { 0xba, 0x4b, 0x00, 0xa0, 0xc9, 0x3e, 0xc9, 0x3b } };
    WCHAR device[60];
    DWORD size = sizeof device, got;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\Setup", L"SystemPartition", RRF_RT_REG_SZ, NULL, device, &size)) return bad(L"윈도우의 부팅 구역을 찾지 못했습니다.");
    swprintf(e->root, 80, L"\\\\?\\GLOBALROOT%ls", device);
    HANDLE h = CreateFileW(e->root, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return bad_code(L"윈도우의 부팅 구역을 열지 못했습니다.", GetLastError());
    PARTITION_INFORMATION_EX p;
    DISK_GEOMETRY g;
    bool ok = DeviceIoControl(h, IOCTL_DISK_GET_PARTITION_INFO_EX, NULL, 0, &p, sizeof p, &got, NULL)
           && DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY, NULL, 0, &g, sizeof g, &got, NULL);
    CloseHandle(h);
    if (!ok || p.PartitionStyle != PARTITION_STYLE_GPT || !IsEqualGUID(&p.Gpt.PartitionType, &type) || !g.BytesPerSector) return bad(L"윈도우의 부팅 구역이 예상한 모양이 아닙니다.");
    e->number = p.PartitionNumber;
    e->start = p.StartingOffset.QuadPart / g.BytesPerSector;
    e->length = p.PartitionLength.QuadPart / g.BytesPerSector;
    e->id = p.Gpt.PartitionId;
    wcscat(e->root, L"\\");
    ULARGE_INTEGER left;
    if (!GetDiskFreeSpaceExW(e->root, NULL, NULL, &left)) {          // 이 주소로 안 되면, 이 프로그램이 켜져 있는 동안만 드라이브 글자를 붙임
        DWORD used = GetLogicalDrives();
        WCHAR c = 'Z';
        while (c > 'D' && used >> (c - 'A') & 1) c--;
        letter[0] = c;
        if (!DefineDosDeviceW(DDD_RAW_TARGET_PATH | DDD_NO_BROADCAST_SYSTEM, letter, device)) { letter[0] = ' '; return bad_code(L"윈도우의 부팅 구역을 읽지 못했습니다.", GetLastError()); }
        atexit(drop_letter);
        swprintf(e->root, 80, L"%ls\\", letter);
        if (!GetDiskFreeSpaceExW(e->root, NULL, NULL, &left)) return bad_code(L"윈도우의 부팅 구역을 읽지 못했습니다.", GetLastError());
    }
    e->left = left.QuadPart;
    return true;
}

static DWORD get_var(const WCHAR *name, void *data, DWORD room) { return GetFirmwareEnvironmentVariableW(name, L"{8BE4DF61-93CA-11D2-AA0D-00E098032B8C}", data, room); }
static bool set_var(const WCHAR *name, const void *data, DWORD size)
{
    return SetFirmwareEnvironmentVariableExW(name, L"{8BE4DF61-93CA-11D2-AA0D-00E098032B8C}", (void *)data, size, 7);   // 저장됨 | 부팅 때 보임 | 실행 중 보임
}
#else
#include "test/fake.h"
#endif
#endif

// ---------------------------------------------------------------- 진행 창. 일은 다른 스레드에서 함

static struct {
    HWND box;
    volatile LONG cancel, ended;
    bool ok;
    bool (*work)(void);
    WCHAR step[160], detail[200];
    volatile LONG percent;                           // 0..1000, 음수면 끝을 모름
    CRITICAL_SECTION lock;
} job;

static void step(const WCHAR *text)
{
    EnterCriticalSection(&job.lock);
    wcscpy(job.step, text);
    job.detail[0] = 0;
    LeaveCriticalSection(&job.lock);
    job.percent = -1;
}

static void detail(ULONGLONG done, ULONGLONG total, const WCHAR *text)
{
    EnterCriticalSection(&job.lock);
    wcsncpy(job.detail, text, 199);
    LeaveCriticalSection(&job.lock);
    job.percent = total ? (LONG)(done * 1000 / total) : -1;
}

static DWORD WINAPI job_thread(void *unused)
{
    (void)unused;
    job.ok = job.work();
    InterlockedExchange(&job.ended, 1);
    return 0;
}

static HRESULT CALLBACK job_event(HWND box, UINT what, WPARAM w, LPARAM l, LONG_PTR data)
{
    static LONG shown;
    static WCHAR last[400];
    (void)l; (void)data;
    if (what == TDN_CREATED) {
        shown = -2;
        last[0] = 0;
        SendMessageW(box, TDM_SET_PROGRESS_BAR_RANGE, 0, MAKELPARAM(0, 1000));
        HANDLE t = CreateThread(NULL, 0, job_thread, NULL, 0, NULL);
        if (t) CloseHandle(t);
        else { job.ok = bad(L"작업을 시작하지 못했습니다."); job.ended = 1; }
    } else if (what == TDN_TIMER) {
        WCHAR text[400];
        EnterCriticalSection(&job.lock);
        swprintf(text, 400, L"%ls\n%ls", job.step, job.detail);
        LeaveCriticalSection(&job.lock);
        if (wcscmp(text, last)) {
            wcscpy(last, text);
            SendMessageW(box, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)text);
        }
        LONG p = job.percent;
        if (p != shown) {
            if ((p < 0) != (shown < 0) || shown == -2) {
                SendMessageW(box, TDM_SET_MARQUEE_PROGRESS_BAR, p < 0, 0);
                SendMessageW(box, TDM_SET_PROGRESS_BAR_MARQUEE, p < 0, 0);
            }
            if (p >= 0) SendMessageW(box, TDM_SET_PROGRESS_BAR_POS, p, 0);
            shown = p;
        }
        if (job.ended) { job.ended = 2; SendMessageW(box, TDM_ENABLE_BUTTON, IDCANCEL, TRUE); SendMessageW(box, TDM_CLICK_BUTTON, IDCANCEL, 0); }
    } else if (what == TDN_BUTTON_CLICKED) {
        if (job.ended == 2) return S_OK;             // 일이 끝나서 프로그램이 스스로 누른 것
        if (w == IDCANCEL) {
            InterlockedExchange(&job.cancel, 1);
            SendMessageW(box, TDM_ENABLE_BUTTON, IDCANCEL, FALSE);
            step(L"멈추는 중입니다...");
        }
        return S_FALSE;
    }
    return S_OK;
}

static bool run_job(const WCHAR *head, const WCHAR *foot, bool (*work)(void))
{
    TASKDIALOGCONFIG c = {
        .cbSize = sizeof c, .hInstance = self, .dwFlags = TDF_SHOW_PROGRESS_BAR | TDF_CALLBACK_TIMER | TDF_CAN_BE_MINIMIZED,
        .dwCommonButtons = TDCBF_CANCEL_BUTTON, .pszWindowTitle = TITLE, .pszMainInstruction = head, .pszContent = L" \n ", .pszFooter = foot,
        .pszMainIcon = MAKEINTRESOURCEW(1), .pfCallback = job_event, .cxWidth = 260,
    };
    job.cancel = job.ended = 0;
    job.ok = false;
    job.work = work;
    step(L"준비하는 중입니다...");
    error_text[0] = 0;
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);     // 받는 동안 잠들지 않게
    HRESULT r = TaskDialogIndirect(&c, NULL, NULL, NULL);
    SetThreadExecutionState(ES_CONTINUOUS);
    return SUCCEEDED(r) && job.ok;
}

// ---------------------------------------------------------------- 파일

#ifndef VBOX
static struct place target;
static struct esp esp;
static ULONGLONG data_size;

static void in_folder(WCHAR *out, const WCHAR *name) { swprintf(out, MAX_PATH, L"%lsSonogonOS%ls%ls", target.root, *name ? L"\\" : L"", name); }
static void in_esp(WCHAR *out, const WCHAR *name) { swprintf(out, MAX_PATH, L"%lsEFI\\SonogonOS%ls%ls", esp.root, *name ? L"\\" : L"", name); }
#endif

static bool there(const WCHAR *path) { return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES; }

static ULONGLONG size_of(const WCHAR *path)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    return GetFileAttributesExW(path, GetFileExInfoStandard, &a) ? (ULONGLONG)a.nFileSizeHigh << 32 | a.nFileSizeLow : 0;
}

static bool write_all(HANDLE h, const void *data, ULONGLONG size)
{
    const char *p = data;
    while (size) {
        DWORD part = size > 4 * MB ? 4 * MB : (DWORD)size, put;
        if (!WriteFile(h, p, part, &put, NULL) || put != part) return false;
        p += part;
        size -= part;
    }
    return true;
}

// 임시 이름으로 다 쓴 다음 이름을 바꿈: 중간에 꺼져도 반쯤 쓴 파일이 남지 않음
static bool save(const WCHAR *path, const void *data, ULONGLONG size)
{
    WCHAR temp[MAX_PATH];
    swprintf(temp, MAX_PATH, L"%ls.new", path);
    HANDLE h = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return bad_code(L"파일을 만들지 못했습니다.", GetLastError());
    bool ok = write_all(h, data, size) && FlushFileBuffers(h);
    DWORD code = GetLastError();
    CloseHandle(h);
    if (ok && !MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { ok = false; code = GetLastError(); }
    if (!ok) { DeleteFileW(temp); return bad_code(L"파일을 저장하지 못했습니다.", code); }
    return true;
}

static const void *resource(const WCHAR *name, DWORD *size)
{
    HRSRC r = FindResourceW(self, name, (PCWSTR)RT_RCDATA);
    *size = r ? SizeofResource(self, r) : 0;
    return r ? LockResource(LoadResource(self, r)) : NULL;
}

#ifndef VBOX
static char *read_small(const WCHAR *path, DWORD *size)      // 1MB보다 작은 파일을 통째로. 끝에 0을 붙임
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFileSize(h, NULL), got = 0;
    char *b = n < MB ? calloc(1, n + 1) : NULL;
    if (b && (!ReadFile(h, b, n, &got, NULL) || got != n)) { free(b); b = NULL; }
    CloseHandle(h);
    if (size) *size = got;
    return b;
}

#endif

// ---------------------------------------------------------------- 내려받기

struct hash { BCRYPT_ALG_HANDLE a; BCRYPT_HASH_HANDLE h; };

static bool hash_open(struct hash *s)
{
    s->a = NULL; s->h = NULL;
    return !BCryptOpenAlgorithmProvider(&s->a, BCRYPT_SHA256_ALGORITHM, NULL, 0) && !BCryptCreateHash(s->a, &s->h, NULL, 0, NULL, 0, 0);
}

static void hash_close(struct hash *s, char hex[65])
{
    UCHAR d[32] = { 0 };
    BCryptFinishHash(s->h, d, 32, 0);
    for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", d[i]);
    BCryptDestroyHash(s->h);
    BCryptCloseAlgorithmProvider(s->a, 0);
}

static ULONGLONG all_done, all_size, speed_from, speed_bytes, speed;      // 전체 진행률과 빠르기
static HINTERNET web;

static void show_progress(ULONGLONG in_piece, const WCHAR *verb)
{
    static ULONGLONG last;
    ULONGLONG now = GetTickCount64(), done = all_done + in_piece;
    if (!all_size || now - last < 250) return;       // all_size가 0이면 진행률을 보여 주지 않는 단계
    if (done > all_size) done = all_size;
    last = now;
    if (!speed_from || done < speed_bytes) { speed_from = now; speed_bytes = done; speed = 0; }
    else if (now - speed_from >= 3000) {
        ULONGLONG s = (done - speed_bytes) * 1000 / (now - speed_from);
        speed = speed ? (speed * 2 + s) / 3 : s;
        speed_from = now;
        speed_bytes = done;
    }
    WCHAR text[200], rest[80] = L"";
    if (speed) {
        ULONGLONG left = (all_size - done) / speed;
        if (left >= 60) swprintf(rest, 80, L", 약 %llu분 남음", (left + 59) / 60);
        else swprintf(rest, 80, L", 곧 끝남");
    }
    swprintf(text, 200, L"%.2f GB / %.2f GB %ls%ls", done / 1e9, all_size / 1e9, verb, rest);
    detail(done, all_size, text);
}

// 한 번의 연결로 at부터 끝까지. 받은 만큼 *have가 늘어남. 0 = 계속해도 됨(다시 연결), 1 = 다 받음, -1 = 멈춰야 함
static int fetch(const WCHAR *host, const WCHAR *path, ULONGLONG from, ULONGLONG *size, ULONGLONG *have, bool ranged, HANDLE out, struct hash *sum)
{
    int result = 0;
    HINTERNET site = WinHttpConnect(web, host, HTTP_PORT, 0), ask = NULL;
    if (site) ask = WinHttpOpenRequest(site, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, HTTP_FLAGS);
    if (!ask) goto end;
    WCHAR range[80];
    if (ranged) {
        swprintf(range, 80, L"Range: bytes=%llu-%llu", from + *have, from + *size - 1);
        if (!WinHttpAddRequestHeaders(ask, range, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD)) goto end;
    }
    if (!WinHttpSendRequest(ask, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) || !WinHttpReceiveResponse(ask, NULL)) {
        bad_code(L"인터넷에 연결하지 못했습니다.", GetLastError());
        goto end;
    }
    DWORD status = 0, n = sizeof status;
    WinHttpQueryHeaders(ask, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &n, NULL);
    if (status != (ranged ? 206u : 200u)) {
        if (ranged && (status == 404 || status == 410)) bad(L"우분투 서버에 이 버전의 시스템 파일이 더 이상 없습니다. 새 버전의 SonogonOS.exe가 필요합니다. (응답 %lu)", status);
        else bad(L"%ls 서버가 파일을 주지 않습니다. (응답 %lu)", host, status);
        result = status == 404 || status == 410 || status == 200 ? -1 : 0;
        goto end;
    }
    if (!ranged) {
        WCHAR length[32] = L"";
        n = sizeof length;
        if (WinHttpQueryHeaders(ask, WINHTTP_QUERY_CONTENT_LENGTH, NULL, length, &n, NULL)) all_size = *size = _wcstoui64(length, NULL, 10);
    }
    static char buffer[256 * 1024];
    while (*have < *size) {
        if (job.cancel) { result = -1; goto end; }
        DWORD want = *size - *have > sizeof buffer ? sizeof buffer : (DWORD)(*size - *have), got = 0;
        if (!WinHttpReadData(ask, buffer, want, &got) || !got) { bad(L"받는 중에 연결이 끊어졌습니다."); goto end; }
        if (!write_all(out, buffer, got)) { bad_code(L"파일을 저장하지 못했습니다.", GetLastError()); result = -1; goto end; }
        if (sum) BCryptHashData(sum->h, (UCHAR *)buffer, got, 0);
        *have += got;
        show_progress(*have, L"받음");
    }
    result = 1;
end:
    if (ask) WinHttpCloseHandle(ask);
    if (site) WinHttpCloseHandle(site);
    return result;
}

// 이미 받아 둔 파일이 온전한지 처음부터 끝까지 읽어서 확인
static bool intact(const WCHAR *path, const struct piece *p)
{
    if (size_of(path) != p->size) return false;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    struct hash sum;
    char hex[65] = "", *b = malloc(MB);
    DWORD got;
    ULONGLONG done = 0;
    if (b && hash_open(&sum)) {
        while (!job.cancel && ReadFile(h, b, MB, &got, NULL) && got) {
            BCryptHashData(sum.h, (UCHAR *)b, got, 0);
            show_progress(done += got, L"확인함");
        }
        hash_close(&sum, hex);
    }
    free(b);
    CloseHandle(h);
    return !strcmp(hex, p->sha);
}

// 받다가 끊기면 이어받고, 다 받으면 내용이 맞는지 확인한 다음 진짜 이름으로 바꿈
static bool download(const WCHAR *path, const struct piece *p)
{
    if (intact(path, p)) { all_done += p->size; return true; }
    if (job.cancel) return false;
    WCHAR part[MAX_PATH];
    swprintf(part, MAX_PATH, L"%ls.part", path);
    HANDLE h = CreateFileW(part, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return bad_code(L"파일을 만들지 못했습니다.", GetLastError());
    struct hash sum;
    if (!hash_open(&sum)) { CloseHandle(h); return bad(L"윈도우의 암호화 기능을 쓸 수 없습니다."); }
    ULONGLONG have = 0;
    char *b = malloc(MB), hex[65] = "";
    DWORD got;
    while (b && !job.cancel && have < p->size && ReadFile(h, b, MB, &got, NULL) && got) {      // 지난번에 받다 만 부분
        if (have + got > p->size) got = (DWORD)(p->size - have);
        BCryptHashData(sum.h, (UCHAR *)b, got, 0);
        show_progress(have += got, L"확인함");
    }
    free(b);
    LARGE_INTEGER at = { .QuadPart = (LONGLONG)have };
    SetFilePointerEx(h, at, NULL, FILE_BEGIN);
    ULONGLONG size = p->size;
    int result = have == size ? 1 : 0;
    for (int tries = 0; !result && tries < 40 && !job.cancel; tries++) {
        ULONGLONG before = have;
        result = fetch(ISO_HOST, ISO_PATH, p->at, &size, &have, true, h, &sum);
        if (have > before) tries = 0;
        if (!result) {
            detail(all_done + have, all_size, L"연결이 끊어져 다시 연결하는 중입니다...");
            for (int i = 0; i < 50 && !job.cancel; i++) Sleep(100);
        }
    }
    FlushFileBuffers(h);
    CloseHandle(h);
    hash_close(&sum, hex);
    if (result != 1) return false;
    if (strcmp(hex, p->sha)) {
        DeleteFileW(part);
        return bad(L"받은 파일의 내용이 다릅니다. 처음부터 다시 받아 주세요.\n(%ls)", p->name);
    }
    if (!MoveFileExW(part, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return bad_code(L"파일 이름을 바꾸지 못했습니다.", GetLastError());
    all_done += p->size;
    return true;
}

// 크롬은 구글이 수시로 새 버전으로 바꾸므로 정해진 값과 비교할 수 없음. HTTPS로 받고 모양만 확인
static bool download_chrome(const WCHAR *path)
{
    WCHAR part[MAX_PATH];
    swprintf(part, MAX_PATH, L"%ls.part", path);
    int result = 0;
    for (int tries = 0; !result && tries < 5 && !job.cancel; tries++) {
        HANDLE h = CreateFileW(part, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return bad_code(L"파일을 만들지 못했습니다.", GetLastError());
        ULONGLONG size = 0, have = 0;
        result = fetch(CHROME_HOST, CHROME_PATH, 0, &size, &have, false, h, NULL);
        if (result == 1 && size < 1000) { bad(L"크롬 설치 파일이 이상합니다."); result = 0; }
        FlushFileBuffers(h);
        CloseHandle(h);
        if (!result) Sleep(2000);
    }
    if (result != 1) { DeleteFileW(part); return false; }
    char head[8] = "";
    DWORD got;
    HANDLE h = CreateFileW(part, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    ReadFile(h, head, 8, &got, NULL);
    CloseHandle(h);
    if (memcmp(head, "!<arch>\n", 8)) { DeleteFileW(part); return bad(L"크롬 설치 파일이 이상합니다."); }
    if (!MoveFileExW(part, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return bad_code(L"파일 이름을 바꾸지 못했습니다.", GetLastError());
    return true;
}

#ifndef VBOX
// ---------------------------------------------------------------- 저장 공간 (data.img)

// 리눅스는 이 파일이 놓인 자리에만 직접 씁니다. 그래서 자리가 모두 정해져 있고, 압축이나 암호화가 없어야 합니다.
static bool make_data(const WCHAR *path, ULONGLONG size)
{
    if (size_of(path) >= GB) return true;            // 이미 있으면 (사용자 파일이 들어 있으므로) 절대 건드리지 않음
    WCHAR temp[MAX_PATH];
    swprintf(temp, MAX_PATH, L"%ls.new", path);
    SECURITY_ATTRIBUTES only = { sizeof only, NULL, FALSE };
    ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;FA;;;SY)(A;;FA;;;BA)", SDDL_REVISION_1, &only.lpSecurityDescriptor, NULL);
    HANDLE h = CreateFileW(temp, GENERIC_READ | GENERIC_WRITE, 0, only.lpSecurityDescriptor ? &only : NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NOT_CONTENT_INDEXED, NULL);
    if (only.lpSecurityDescriptor) LocalFree(only.lpSecurityDescriptor);
    if (h == INVALID_HANDLE_VALUE) return bad_code(L"저장 공간을 만들지 못했습니다.", GetLastError());
    USHORT none = COMPRESSION_FORMAT_NONE;
    DWORD got;
    DeviceIoControl(h, FSCTL_SET_COMPRESSION, &none, sizeof none, NULL, 0, &got, NULL);
    BY_HANDLE_FILE_INFORMATION info;
    LARGE_INTEGER end = { .QuadPart = (LONGLONG)size }, at;
    bool ok = GetFileInformationByHandle(h, &info) && !(info.dwFileAttributes & (FILE_ATTRIBUTE_COMPRESSED | FILE_ATTRIBUTE_ENCRYPTED | FILE_ATTRIBUTE_SPARSE_FILE))
           && SetFilePointerEx(h, end, NULL, FILE_BEGIN) && SetEndOfFile(h);
    if (ok && !(privilege(SE_MANAGE_VOLUME_NAME) && SetFileValidData(h, (LONGLONG)size))) {     // 안 되면 0으로 채움 (오래 걸림)
        char *zero = calloc(1, 4 * MB);
        at.QuadPart = 0;
        ok = zero && SetFilePointerEx(h, at, NULL, FILE_BEGIN);
        for (ULONGLONG done = 0; ok && done < size; done += 4 * MB) {
            if (job.cancel) { ok = false; break; }
            ok = write_all(h, zero, size - done > 4 * MB ? 4 * MB : size - done);
            detail(done, size, L"저장 공간을 준비하는 중입니다...");
        }
        free(zero);
    }
    char *mark = calloc(1, 4096);
    if (mark) memcpy(mark, EMPTY_MARK, 16);
    for (int i = 0; i < 2 && ok; i++) {
        at.QuadPart = i ? (LONGLONG)(size - 4096) : 0;
        ok = mark && SetFilePointerEx(h, at, NULL, FILE_BEGIN) && write_all(h, mark, 4096);
    }
    free(mark);
    ok = ok && FlushFileBuffers(h);
    DWORD code = GetLastError();
    CloseHandle(h);
    if (ok && !MoveFileExW(temp, path, MOVEFILE_WRITE_THROUGH)) { ok = false; code = GetLastError(); }
    if (!ok) { DeleteFileW(temp); return job.cancel ? false : bad_code(L"저장 공간을 만들지 못했습니다.", code); }
    return true;
}

// ---------------------------------------------------------------- 메인보드의 부팅 목록

static const WCHAR SHIM[] = L"\\EFI\\SonogonOS\\shimx64.efi";

static int find_entry(void)                          // 우리 항목의 번호, 없으면 -1
{
    static BYTE v[4096];
    for (int i = 0; i < 0x200; i++) {
        WCHAR name[9];
        swprintf(name, 9, L"Boot%04X", i);
        DWORD n = get_var(name, v, sizeof v);
        for (DWORD k = 6; n && k + sizeof SHIM <= n; k++)
            if (!memcmp(v + k, SHIM, sizeof SHIM)) return i;
    }
    return -1;
}

static int free_entry(void)
{
    BYTE v[8];
    for (int i = 0x10; i < 0x200; i++) {
        WCHAR name[9];
        swprintf(name, 9, L"Boot%04X", i);
        SetLastError(0);
        if (!get_var(name, v, sizeof v) && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return i;
    }
    return -1;
}

static bool windows_locked;                          // 윈도우 드라이브가 암호화되어 있음

static bool add_entry(void)
{
    if (!privilege(SE_SYSTEM_ENVIRONMENT_NAME)) return bad_code(L"메인보드 설정을 바꿀 권한이 없습니다.", GetLastError());
#pragma pack(push, 1)
    struct {
        DWORD attributes; WORD path_size; WCHAR name[10];
        struct { BYTE type, sub; WORD size; DWORD number; ULONGLONG start, length; GUID id; BYTE format, signature; } disk;
        struct { BYTE type, sub; WORD size; WCHAR path[sizeof SHIM / 2]; } file;
        BYTE end[4];
    } e = { 1, sizeof e.disk + sizeof e.file + 4, L"SonogonOS",
            { 4, 1, sizeof e.disk, esp.number, esp.start, esp.length, esp.id, 2, 2 }, { 4, 4, sizeof e.file, { 0 } }, { 0x7f, 0xff, 4, 0 } };
#pragma pack(pop)
    memcpy(e.file.path, SHIM, sizeof SHIM);
    int n = find_entry();
    if (n < 0) n = free_entry();
    if (n < 0) return bad(L"메인보드의 부팅 목록에 빈자리가 없습니다.");
    WCHAR name[9];
    swprintf(name, 9, L"Boot%04X", n);
    if (!set_var(name, &e, sizeof e)) return bad_code(L"메인보드의 부팅 목록에 추가하지 못했습니다.", GetLastError());
    // 맨 앞에 넣음: 켜면 선택 화면이 먼저 나옴. 윈도우 드라이브가 암호화되어 있으면 선택 화면을 거칠 때 복구 키를 물을 수 있으므로 맨 뒤에 붙임
    WORD old[255], order[256];
    DWORD size = get_var(L"BootOrder", old, sizeof old), k = 0;
    if (!size && GetLastError() != ERROR_ENVVAR_NOT_FOUND) return bad_code(L"메인보드의 부팅 순서를 읽지 못했습니다.", GetLastError());
    if (!windows_locked) order[k++] = (WORD)n;
    for (DWORD i = 0; i < size / 2; i++) if (old[i] != n) order[k++] = old[i];
    if (windows_locked) order[k++] = (WORD)n;
    if ((k * 2 != size || memcmp(old, order, size)) && !set_var(L"BootOrder", order, k * 2)) return bad_code(L"메인보드의 부팅 순서에 추가하지 못했습니다.", GetLastError());
    return true;
}

static void remove_entry(void)
{
    privilege(SE_SYSTEM_ENVIRONMENT_NAME);
    for (int n; (n = find_entry()) >= 0;) {
        WORD order[256], next = 0;
        DWORD size = get_var(L"BootOrder", order, sizeof order), k = 0;
        for (DWORD i = 0; i < size / 2; i++) if (order[i] != n) order[k++] = order[i];
        if (k && k != size / 2) set_var(L"BootOrder", order, k * 2);
        if (get_var(L"BootNext", &next, 2) == 2 && next == n) set_var(L"BootNext", NULL, 0);
        WCHAR name[9];
        swprintf(name, 9, L"Boot%04X", n);
        if (!set_var(name, NULL, 0)) break;
    }
}

// ---------------------------------------------------------------- 설치

static bool start_config_is_ours(const WCHAR *path)          // 없거나 우리 것이면 참
{
    if (!there(path)) return true;
    char *old = read_small(path, NULL);
    bool ours = old && !strncmp(old, OURS, sizeof OURS - 1);
    free(old);
    return ours;
}

// 선택 화면이 읽고 쓰는 1KB 파일. once면 이번 한 번은 묻지 않고 SonogonOS를 켬
static bool put_choice(bool once)
{
    char text[1025];
    int n = sprintf(text, "# GRUB Environment Block\nlast=%s\n%s", once ? "sonogon" : "windows", once ? "once=1\n" : "");
    memset(text + n, '#', 1024 - n);
    WCHAR path[MAX_PATH];
    in_esp(path, L"choice.env");
    return save(path, text, 1024);
}

static bool put_menu(void)
{
    WCHAR path[MAX_PATH], name[40];
    for (unsigned i = 0; i < MENUS; i++) {
        swprintf(name, 40, L"MENU_%ls", MENU[i]);
        *wcschr(name, L'.') = 0;
        _wcsupr(name);
        DWORD size;
        const void *data = resource(name, &size);
        in_esp(path, MENU[i]);
        if (!data) return bad(L"설치 파일이 손상되었습니다.");
        if (!save(path, data, size)) return false;
    }
    in_esp(path, L"choice.env");
    return there(path) || put_choice(false);
}

static bool put_config(void)
{
    WCHAR path[MAX_PATH];
    DWORD size;
    const char *form = resource(L"CONFIG", &size);
    if (!form) return bad(L"설치 파일이 손상되었습니다.");
    char text[8192], uuid[20];
    sprintf(uuid, "%016llX", target.serial);
    DWORD n = 0;
    for (DWORD i = 0; i < size && n < sizeof text - 40;) {
        if (!strncmp(form + i, "@UUID@", 6)) { n += sprintf(text + n, "%s", uuid); i += 6; }
        else if (!strncmp(form + i, "@FOLDER@", 8)) { n += sprintf(text + n, "/SonogonOS"); i += 8; }
        else text[n++] = form[i++];
    }
    in_esp(path, L"grub.cfg");
    if (!save(path, text, n)) return false;
    swprintf(path, MAX_PATH, L"%lsboot\\grub\\grub.cfg", esp.root);
    if (!start_config_is_ours(path)) return bad(L"이 PC의 부팅 구역에 다른 리눅스의 설정(\\boot\\grub\\grub.cfg)이 있어서 멈췄습니다.");
    const void *start = resource(L"START", &size);
    return start && save(path, start, size);
}

static bool make_folder(void)
{
    WCHAR path[MAX_PATH];
    in_folder(path, L"");
    // 관리자만 바꿀 수 있게: 다른 사용자나 프로그램이 시스템 파일을 바꿔치기하지 못함
    SECURITY_ATTRIBUTES only = { sizeof only, NULL, FALSE };
    ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;GRGX;;;BU)", SDDL_REVISION_1, &only.lpSecurityDescriptor, NULL);
    bool made = CreateDirectoryW(path, only.lpSecurityDescriptor ? &only : NULL);
    DWORD code = GetLastError();
    if (only.lpSecurityDescriptor) LocalFree(only.lpSecurityDescriptor);
    if (!made && code != ERROR_ALREADY_EXISTS) return bad_code(L"폴더를 만들지 못했습니다.", code);
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        USHORT none = COMPRESSION_FORMAT_NONE;       // 드라이브 전체가 압축되어 있어도 이 폴더는 압축하지 않음
        DWORD got;
        DeviceIoControl(h, FSCTL_SET_COMPRESSION, &none, sizeof none, NULL, 0, &got, NULL);
        CloseHandle(h);
    }
    return true;
}

static void add_shortcuts(void)
{
    WCHAR exe[MAX_PATH], me[MAX_PATH], path[MAX_PATH], text[MAX_PATH + 32];
    in_folder(exe, L"SonogonOS.exe");
    GetModuleFileNameW(NULL, me, MAX_PATH);
    if (_wcsicmp(me, exe)) CopyFileW(me, exe, FALSE);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    static const int where[] = { CSIDL_COMMON_DESKTOPDIRECTORY, CSIDL_COMMON_PROGRAMS };
    for (int i = 0; i < 2; i++) {
        IShellLinkW *link;
        IPersistFile *file;
        if (FAILED(SHGetFolderPathW(NULL, where[i], NULL, 0, path))) continue;
        wcscat(path, L"\\SonogonOS로 다시 시작.lnk");
        if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link))) continue;
        link->lpVtbl->SetPath(link, exe);
        link->lpVtbl->SetDescription(link, L"컴퓨터를 다시 시작해 SonogonOS를 켭니다");
        if (SUCCEEDED(link->lpVtbl->QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
            file->lpVtbl->Save(file, path, TRUE);
            file->lpVtbl->Release(file);
        }
        link->lpVtbl->Release(link);
    }
    HKEY key;                                        // 윈도우 설정 > 앱 에서 제거할 수 있게
    if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SonogonOS", 0, NULL, 0, KEY_WRITE, NULL, &key, NULL)) {
        swprintf(text, MAX_PATH + 32, L"\"%ls\" /remove", exe);
        RegSetValueExW(key, L"DisplayName", 0, REG_SZ, (BYTE *)L"SonogonOS", 20);
        RegSetValueExW(key, L"DisplayVersion", 0, REG_SZ, (BYTE *)L"2.9.10", sizeof L"2.9.10");
        RegSetValueExW(key, L"DisplayIcon", 0, REG_SZ, (BYTE *)exe, (DWORD)(wcslen(exe) + 1) * 2);
        RegSetValueExW(key, L"UninstallString", 0, REG_SZ, (BYTE *)text, (DWORD)(wcslen(text) + 1) * 2);
        DWORD one = 1, kb = (DWORD)((data_size + base.size + 200 * MB) / 1024);
        RegSetValueExW(key, L"NoModify", 0, REG_DWORD, (BYTE *)&one, 4);
        RegSetValueExW(key, L"NoRepair", 0, REG_DWORD, (BYTE *)&one, 4);
        RegSetValueExW(key, L"EstimatedSize", 0, REG_DWORD, (BYTE *)&kb, 4);
        RegCloseKey(key);
    }
}

static bool install(void)
{
    WCHAR path[MAX_PATH], temp[MAX_PATH];
    DWORD size;
    const void *data;
    if (!make_folder()) return false;

    step(L"시스템 파일을 받는 중입니다. 다른 일을 하셔도 됩니다.");
    web = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64)", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!web) return bad_code(L"인터넷 기능을 쓸 수 없습니다.", GetLastError());
    WinHttpSetTimeouts(web, 20000, 20000, 30000, 30000);
    all_done = speed_from = speed = 0;
    all_size = base.size;
    for (unsigned i = 0; i < BOOTS; i++) all_size += boots[i].size;
    in_folder(path, L"base.squashfs");
    bool ok = download(path, &base);
    for (unsigned i = 0; ok && i < BOOTS; i++) {
        in_folder(path, boots[i].name);
        ok = download(path, &boots[i]);
    }
    in_folder(path, L"chrome.deb");
    if (ok && size_of(path) < 1000) {
        step(L"Google Chrome을 받는 중입니다.");
        all_done = 0;
        all_size = 150 * MB;
        speed_from = 0;
        if (!download_chrome(path)) ok = job.cancel ? false : true;      // 크롬만 실패하면 나머지는 계속 설치 (나중에 다시 실행하면 받음)
    }
    WinHttpCloseHandle(web);
    if (!ok) return false;
    all_done = all_size = 0;

    step(L"SonogonOS를 설치하는 중입니다.");
    in_folder(path, L"sonogon.squashfs");
    data = resource(L"LAYER", &size);
    if (!data) return bad(L"설치 파일이 손상되었습니다.");
    if (!save(path, data, size)) return false;
    in_folder(path, L"data.img");
    if (!make_data(path, data_size)) return false;
    if (job.cancel) return false;

    step(L"부팅 파일을 넣는 중입니다.");
    static const WCHAR *const folders[] = { L"EFI", L"EFI\\SonogonOS", L"boot", L"boot\\grub" };
    for (int i = 0; i < 4; i++) {
        swprintf(path, MAX_PATH, L"%ls%ls", esp.root, folders[i]);
        if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return bad_code(L"부팅 구역에 폴더를 만들지 못했습니다.", GetLastError());
    }
    for (unsigned i = 0; i < BOOTS; i++) {
        in_folder(temp, boots[i].name);
        in_esp(path, boots[i].name);
        if (intact(path, &boots[i])) continue;
        DeleteFileW(path);                           // 구역이 작으므로 옛 파일을 먼저 지움
        if (!CopyFileW(temp, path, FALSE) || !intact(path, &boots[i])) return bad_code(L"부팅 구역에 파일을 넣지 못했습니다.", GetLastError());
    }
    in_esp(path, L"initrd.img");
    data = resource(L"INITRD", &size);
    DeleteFileW(path);
    if (!data || !save(path, data, size) || !put_menu() || !put_config()) return error_text[0] ? false : bad(L"설치 파일이 손상되었습니다.");
    if (!add_entry()) return false;
    add_shortcuts();

    swprintf(path, 64, L"\\\\.\\%c:", target.root[0]);       // 리눅스가 바로 읽을 수 있도록 디스크에 모두 기록
    HANDLE v = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (v != INVALID_HANDLE_VALUE) { FlushFileBuffers(v); CloseHandle(v); }
    return true;
}

// ---------------------------------------------------------------- 다시 시작과 제거

static bool restart_into(void)
{
    if (!privilege(SE_SYSTEM_ENVIRONMENT_NAME)) return bad_code(L"메인보드 설정을 바꿀 권한이 없습니다.", GetLastError());
    int n = find_entry();
    if (n < 0) {                                     // 메인보드 초기화나 펌웨어 업데이트로 사라졌으면 다시 넣음
        if (!add_entry()) return false;
        n = find_entry();
    }
    if (!put_choice(true)) return false;
    WORD next = (WORD)n;
    if (n < 0 || !set_var(L"BootNext", &next, 2)) return bad_code(L"다음 부팅을 SonogonOS로 정하지 못했습니다.", GetLastError());
    HINSTANCE r = ShellExecuteW(NULL, L"open", L"shutdown.exe", L"/r /t 0", NULL, SW_HIDE);
    if ((INT_PTR)r <= 32) return bad(L"다시 시작하지 못했습니다. 시작 메뉴에서 직접 다시 시작해 주세요. SonogonOS가 켜집니다.");
    return true;
}

static bool remove_all(void)
{
    static const WCHAR *const files[] = { L"base.squashfs", L"base.squashfs.part", L"sonogon.squashfs", L"sonogon.squashfs.new", L"data.img", L"data.img.new", L"chrome.deb", L"chrome.deb.part",
                                          L"shimx64.efi", L"grubx64.efi", L"mmx64.efi", L"vmlinuz", L"initrd.img", L"initrd.img.new", L"grub.cfg", L"grub.cfg.new", L"choice.env", L"choice.env.new", L"SonogonOS.exe" };
    WCHAR path[MAX_PATH];
    step(L"SonogonOS를 지우는 중입니다.");
    remove_entry();
    for (unsigned i = 0; i < sizeof files / sizeof *files; i++) {     // 우리가 만든 파일만 이름으로 지움
        in_esp(path, files[i]);
        DeleteFileW(path);
    }
    for (unsigned i = 0; i < MENUS; i++) {
        in_esp(path, MENU[i]);
        DeleteFileW(path);
        wcscat(path, L".new");
        DeleteFileW(path);
    }
    in_esp(path, L"");
    RemoveDirectoryW(path);
    swprintf(path, MAX_PATH, L"%lsboot\\grub\\grub.cfg", esp.root);
    if (there(path) && start_config_is_ours(path)) DeleteFileW(path);
    swprintf(path, MAX_PATH, L"%lsboot\\grub", esp.root);             // 비어 있을 때만 지워짐
    if (RemoveDirectoryW(path)) { swprintf(path, MAX_PATH, L"%lsboot", esp.root); RemoveDirectoryW(path); }

    static const int where[] = { CSIDL_COMMON_DESKTOPDIRECTORY, CSIDL_COMMON_PROGRAMS };
    for (int i = 0; i < 2; i++)
        if (SUCCEEDED(SHGetFolderPathW(NULL, where[i], NULL, 0, path))) { wcscat(path, L"\\SonogonOS로 다시 시작.lnk"); DeleteFileW(path); }
    RegDeleteKeyW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SonogonOS");
    for (unsigned i = 0; i < sizeof files / sizeof *files; i++) {
        in_folder(path, files[i]);
        for (int k = 0; there(path) && !DeleteFileW(path) && k < 20; k++) Sleep(200);
    }
    for (unsigned i = 0; i < BOOTS; i++) {
        WCHAR name[64];
        swprintf(name, 64, L"%ls.part", boots[i].name);
        in_folder(path, name);
        DeleteFileW(path);
    }
    in_folder(path, L"");
    if (!RemoveDirectoryW(path) && GetLastError() != ERROR_FILE_NOT_FOUND) return bad(L"%ls 폴더에 다른 파일이 있어서 폴더는 남겨 두었습니다.", path);
    return true;
}

// 설치 폴더 안에서 실행 중이면 자기 자신을 지울 수 없으므로, 임시 폴더에 복사해서 그쪽이 지우게 함
static bool move_out(void)
{
    WCHAR me[MAX_PATH], home[MAX_PATH], temp[MAX_PATH];
    GetModuleFileNameW(NULL, me, MAX_PATH);
    in_folder(home, L"SonogonOS.exe");
    if (_wcsicmp(me, home)) return false;
    GetTempPathW(MAX_PATH - 40, temp);
    swprintf(temp + wcslen(temp), 40, L"SonogonOS-remove-%lu.exe", GetCurrentProcessId());
    if (!CopyFileW(me, temp, FALSE)) return false;
    MoveFileExW(temp, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    return (INT_PTR)ShellExecuteW(NULL, L"open", temp, L"/remove-now", NULL, SW_SHOWNORMAL) > 32;
}

// ---------------------------------------------------------------- 순서

static bool installed_on(const struct place *p)
{
    target = *p;
    WCHAR path[MAX_PATH];
    in_folder(path, L"base.squashfs");
    if (size_of(path) != base.size) return false;
    in_folder(path, L"sonogon.squashfs");
    return there(path);
}

static ULONGLONG choose_size(const struct place *p, ULONGLONG have)      // 저장 공간 크기. 0이면 자리가 모자람
{
    ULONGLONG need = base.size + 250 * MB, left = p->left + have;
    if (left < need + 5 * GB + 4 * GB) return 0;     // 윈도우 몫으로 5GB는 남기고, 저장 공간은 적어도 4GB
    ULONGLONG room = (left - need - 5 * GB) / 2;
    if (room < 4 * GB) room = 4 * GB;
    if (room > 40 * GB) room = 40 * GB;
    return room / GB * GB;
}

static void remove_flow(bool confirmed)
{
    WCHAR text[600];
    if (!confirmed) {
        swprintf(text, 600, L"SonogonOS와 그 안에서 저장한 파일, Chrome 로그인 정보가 모두 지워집니다. 되돌릴 수 없습니다.\n\n%lsSonogonOS 폴더와 부팅 항목만 지우고, 윈도우와 윈도우의 파일은 그대로 둡니다.", target.root);
        TASKDIALOG_BUTTON b[] = { { 101, L"SonogonOS 제거" } };
        if (ask(L"SonogonOS를 제거할까요?", text, NULL, TD_WARNING_ICON, b, 1, TDCBF_CANCEL_BUTTON, IDCANCEL) != 101) return;
        if (move_out()) return;
    }
    if (run_job(L"SonogonOS를 제거하고 있습니다", NULL, remove_all)) ask(L"SonogonOS를 제거했습니다", L"윈도우는 그대로입니다.", NULL, NULL, NULL, 0, TDCBF_CLOSE_BUTTON, 0);
    else ask(L"제거를 마쳤습니다", error_text, NULL, TD_INFORMATION_ICON, NULL, 0, TDCBF_CLOSE_BUTTON, 0);
}

static void restart_flow(void)
{
    if (!restart_into()) stop(L"다시 시작하지 못했습니다", error_text);
}

static void install_flow(void)
{
    if (run_job(L"SonogonOS를 설치하고 있습니다", L"취소해도 받은 부분은 남아 있어서, 다시 실행하면 이어서 받습니다.", install)) {
        TASKDIALOG_BUTTON b[] = { { 101, L"지금 다시 시작해서 SonogonOS 켜기\n열어 둔 작업을 먼저 저장해 주세요." }, { 102, L"나중에\n바탕화면의 \"SonogonOS로 다시 시작\"을 누르면 켜집니다." } };
        if (ask(L"설치가 끝났습니다", windows_locked ? L"컴퓨터를 그냥 켜면 지금처럼 윈도우가 켜집니다." : L"이제 전원을 켜면 Windows와 SonogonOS 가운데 고르는 화면이 나옵니다.\n10초 동안 고르지 않으면 지난번에 쓴 것이 켜집니다.", L"처음 켤 때는 준비하느라 조금 더 걸립니다.", NULL, b, 2, 0, 102) == 101) restart_flow();
    } else if (job.cancel) {
        ask(L"설치를 멈췄습니다", L"다시 실행하면 이어서 받습니다. 부팅 설정은 바꾸지 않았습니다.", NULL, TD_INFORMATION_ICON, NULL, 0, TDCBF_CLOSE_BUTTON, 0);
    } else {
        stop(L"설치하지 못했습니다", error_text);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE unused, PWSTR line, int show)
{
    (void)unused; (void)show;
    self = instance;
    InitializeCriticalSection(&job.lock);
    INITCOMMONCONTROLSEX all = { sizeof all, ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&all);
    HANDLE one = CreateMutexW(NULL, FALSE, L"Global\\SonogonOS-setup");
    for (int i = 0; one && GetLastError() == ERROR_ALREADY_EXISTS; i++) {         // 제거하려고 방금 자신을 복사한 경우에는 잠깐 기다림
        if (i == 20 || !wcsstr(line, L"/remove-now")) { stop(L"이미 실행 중입니다", L"열려 있는 SonogonOS 창을 확인해 주세요."); return 1; }
        CloseHandle(one);
        Sleep(250);
        one = CreateMutexW(NULL, FALSE, L"Global\\SonogonOS-setup");
    }

    if (!is_x64()) { stop(L"이 PC에는 설치할 수 없습니다", L"ARM 프로세서를 쓰는 PC는 지원하지 않습니다. 인텔이나 AMD 프로세서가 필요합니다."); return 1; }
    if (!is_uefi()) { stop(L"이 PC에는 설치할 수 없습니다", L"윈도우가 예전 방식(레거시 BIOS)으로 설치되어 있습니다. UEFI 방식의 PC가 필요합니다."); return 1; }
    if (!find_esp(&esp)) { stop(L"이 PC에는 설치할 수 없습니다", error_text); return 1; }

    // 윈도우 드라이브를 먼저, 안 되면 다른 내장 드라이브
    struct place list[26], *windows = NULL, *found = NULL;
    int n = 0;
    WCHAR win[MAX_PATH];
    GetWindowsDirectoryW(win, MAX_PATH);
    for (int pass = 0; pass < 2; pass++)
        for (WCHAR c = 'A'; c <= 'Z'; c++) {
            if ((c == towupper(win[0])) != (pass == 0)) continue;
            struct place p = { .root = { c, ':', '\\', 0 } };
            ULARGE_INTEGER left;
            if (GetDriveTypeW(p.root) != DRIVE_FIXED || !GetDiskFreeSpaceExW(p.root, NULL, NULL, &left)) continue;
            p.left = left.QuadPart;
            look(&p);
            list[n++] = p;
            if (!pass) windows = &list[0];
        }
    windows_locked = windows && windows->locked;
    for (int i = 0; i < n && !found; i++) if (list[i].plain && installed_on(&list[i])) found = &list[i];

    WCHAR path[MAX_PATH], text[1400];
    if (found) {
        target = *found;
        if (wcsstr(line, L"/remove-now")) { remove_flow(true); return 0; }
        if (wcsstr(line, L"/remove")) { remove_flow(false); return 0; }
        in_folder(path, L"data.img");
        data_size = size_of(path);
        if (data_size < GB) data_size = choose_size(found, 0);
        TASKDIALOG_BUTTON b[] = { { 101, L"다시 시작해서 SonogonOS 켜기\n열어 둔 작업을 먼저 저장해 주세요." }, { 102, L"고치기 또는 업데이트\nSonogonOS에 저장한 파일은 그대로 둡니다." }, { 103, L"SonogonOS 제거" } };
        switch (ask(L"SonogonOS가 설치되어 있습니다", L"무엇을 할까요?", NULL, NULL, b, 3, TDCBF_CANCEL_BUTTON, IDCANCEL)) {
        case 101: restart_flow(); break;
        case 102: install_flow(); break;
        case 103: remove_flow(false); break;
        }
        return 0;
    }
    if (wcsstr(line, L"/remove")) {                  // 받다 만 상태에서도 지울 수 있게
        for (int i = 0; i < n && !found; i++) { target = list[i]; in_folder(path, L""); if (there(path)) found = &list[i]; }
        if (!found) { stop(L"제거할 것이 없습니다", L"이 PC에 SonogonOS가 설치되어 있지 않습니다."); return 0; }
        remove_flow(wcsstr(line, L"/remove-now") != NULL);
        return 0;
    }

    MEMORYSTATUSEX memory = { .dwLength = sizeof memory };
    GlobalMemoryStatusEx(&memory);
    if (memory.ullTotalPhys < 3400 * MB) { stop(L"이 PC에는 설치할 수 없습니다", L"메모리(RAM)가 4GB 이상 필요합니다."); return 1; }
    DWORD initrd;
    resource(L"INITRD", &initrd);
    ULONGLONG boot = initrd + 2 * MB, put = 0;
    for (unsigned i = 0; i < BOOTS; i++) boot += boots[i].size;
    for (unsigned i = 0; i < BOOTS; i++) { in_esp(path, boots[i].name); put += size_of(path); }
    in_esp(path, L"initrd.img");
    put += size_of(path);
    if (esp.left + put < boot) {
        swprintf(text, 1400, L"윈도우의 부팅 구역(EFI)에 빈자리가 모자랍니다. %llu MB가 필요한데 %llu MB만 남아 있습니다.", boot / MB, esp.left / MB);
        stop(L"이 PC에는 설치할 수 없습니다", text);
        return 1;
    }
    swprintf(path, MAX_PATH, L"%lsboot\\grub\\grub.cfg", esp.root);
    if (!start_config_is_ours(path)) { stop(L"이 PC에는 설치할 수 없습니다", L"부팅 구역에 다른 리눅스의 설정(\\boot\\grub\\grub.cfg)이 이미 있습니다. 덮어쓰지 않고 멈췄습니다."); return 1; }

    struct place *use = NULL;
    for (int i = 0; i < n && !use; i++) {
        target = list[i];
        in_folder(path, L"base.squashfs.part");
        ULONGLONG have = size_of(path);
        in_folder(path, L"base.squashfs");
        have += size_of(path);
        if (list[i].plain && list[i].internal && (data_size = choose_size(&list[i], have))) use = &list[i];
    }
    if (!use) {
        if (windows && windows->locked)
            stop(L"이 PC에는 바로 설치할 수 없습니다", L"윈도우 드라이브가 암호화(BitLocker 또는 장치 암호화)되어 있어서, 다른 운영체제가 읽을 수 없습니다. 아무것도 바꾸지 않았습니다.\n\n"
                 L"설치하려면 윈도우 설정 > 개인 정보 및 보안 > 장치 암호화를 끄고, 암호 해독이 끝난 다음 다시 실행해 주세요. 암호화를 끄면 PC를 잃어버렸을 때 다른 사람이 파일을 볼 수 있습니다.");
        else {
            swprintf(text, 1400, L"빈 공간이 모자랍니다. 윈도우 드라이브에 적어도 %llu GB가 비어 있어야 합니다. 지금은 %llu GB가 비어 있습니다.", (base.size + 250 * MB + 9 * GB) / GB + 1, windows ? windows->left / GB : 0);
            stop(L"이 PC에는 설치할 수 없습니다", text);
        }
        return 1;
    }
    target = *use;
    swprintf(text, 1400, L"USB 없이 이 PC에 설치합니다. 윈도우와 파일은 그대로 있고, 언제든 제거할 수 있습니다.\n\n"
             L"•  %lsSonogonOS 폴더에 %llu GB를 씁니다. (그중 %llu GB는 SonogonOS에서 저장할 공간)\n"
             L"•  우분투와 구글의 공식 서버에서 약 4.5 GB를 받습니다. 인터넷에 따라 10분에서 1시간쯤 걸립니다.\n"
             L"•  파티션을 나누거나 포맷하지 않습니다.\n"
             L"•  %ls",
             target.root, (base.size + 250 * MB + data_size) / GB + 1, data_size / GB,
             windows_locked ? L"메인보드의 부팅 목록 맨 뒤에 SonogonOS를 추가합니다. 평소에는 지금처럼 윈도우가 켜집니다." : L"전원을 켤 때 Windows와 SonogonOS 가운데 고르는 화면이 나옵니다.");
    TASKDIALOG_BUTTON b[] = { { 101, L"설치하기" } };
    if (ask(L"SonogonOS를 설치할까요?", text, L"Google Chrome은 구글의 이용 약관에 따라 설치됩니다.", NULL, b, 1, TDCBF_CANCEL_BUTTON, 101) == 101) install_flow();
    return 0;
}
#endif
