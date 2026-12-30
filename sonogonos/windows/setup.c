// SonogonOS.exe: USB 메모리에 SonogonOS를 넣고, 컴퓨터를 다시 시작해 그 USB로 켜게 해 줍니다.
//
// 하는 일은 USB에 EFI\BOOT\BOOTX64.EFI 파일 하나를 넣는 것뿐입니다. 포맷하지 않고,
// 하드디스크와 윈도우 부팅 설정은 건드리지 않습니다. 관리자 권한도 필요 없습니다.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { LINK = 1000, RESCAN = 1100, FORMAT, RESTART, REPLACE, BACK };
static const char MARK[] = "SonogonOS ready";        // 우리 파일인지 알아보는 표시

static const void *efi;
static DWORD efi_size;

struct drive { WCHAR root[4], label[64], fs[16]; ULONGLONG total, left; };

// ---------------------------------------------------------------- 대화 상자. 마지막 항목이 Enter를 눌렀을 때의 기본 선택(안전한 쪽)

static int ask(const WCHAR *head, const WCHAR *body, const WCHAR *foot, PCWSTR icon,
               const TASKDIALOG_BUTTON *links, int n, DWORD common)
{
    TASKDIALOGCONFIG c = {
        .cbSize = sizeof c, .hInstance = GetModuleHandleW(NULL),
        .dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (n ? TDF_USE_COMMAND_LINKS : 0) | TDF_SIZE_TO_CONTENT,
        .dwCommonButtons = common, .pszWindowTitle = L"SonogonOS", .pszMainInstruction = head, .pszContent = body,
        .cButtons = n, .pButtons = links, .nDefaultButton = n ? links[n - 1].nButtonID : 0, .pszFooter = foot,
    };
    if (icon) c.pszMainIcon = icon;
    else c.pszMainIcon = MAKEINTRESOURCEW(1);
    if (foot) c.pszFooterIcon = TD_INFORMATION_ICON;
    int hit = IDCANCEL;
    if (FAILED(TaskDialogIndirect(&c, &hit, NULL, NULL))) {
        MessageBoxW(NULL, L"창을 띄우지 못했습니다. 윈도우 10 이상에서 실행해 주세요.", L"SonogonOS", MB_ICONERROR);
        ExitProcess(1);
    }
    return hit;
}

static void failed(const WCHAR *what, DWORD code)
{
    WCHAR why[300] = L"", text[500];
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code, 0, why, 300, NULL);
    swprintf(text, 500, L"%ls\n(오류 %lu)", why, code);
    ask(what, text, NULL, TD_ERROR_ICON, NULL, 0, TDCBF_CLOSE_BUTTON);
}

// ---------------------------------------------------------------- 이 컴퓨터 살펴보기

static bool secure_boot(void)
{
    DWORD on = 0, size = sizeof on;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State",
                 L"UEFISecureBootEnabled", RRF_RT_REG_DWORD, NULL, &on, &size);
    return on == 1;
}

static bool old_bios(void)
{
    FIRMWARE_TYPE t = FirmwareTypeUnknown;
    return GetFirmwareType(&t) && t == FirmwareTypeBios;
}

static bool arm_pc(void)
{
    USHORT process = 0, native = 0;
    return IsWow64Process2(GetCurrentProcess(), &process, &native) && native == IMAGE_FILE_MACHINE_ARM64;
}

static int find_drives(struct drive *d, int max)     // USB 메모리만. 내장 디스크는 아예 보여 주지 않음
{
    int n = 0;
    SetErrorMode(SEM_FAILCRITICALERRORS);
    for (int i = 2; i < 26 && n < max; i++) {
        if (!(GetLogicalDrives() >> i & 1)) continue;
        struct drive *x = &d[n];
        memset(x, 0, sizeof *x);
        swprintf(x->root, 4, L"%c:\\", L'A' + i);
        if (GetDriveTypeW(x->root) != DRIVE_REMOVABLE) continue;
        ULARGE_INTEGER left = { 0 }, total = { 0 };
        if (!GetVolumeInformationW(x->root, x->label, 64, NULL, NULL, NULL, x->fs, 16)) continue;   // 빈 카드 슬롯
        GetDiskFreeSpaceExW(x->root, &left, &total, NULL);
        x->left = left.QuadPart;
        x->total = total.QuadPart;
        n++;
    }
    return n;
}

static bool fat(const struct drive *d) { return !wcsncmp(d->fs, L"FAT", 3); }   // UEFI가 읽을 수 있는 형식 (exFAT, NTFS는 안 됨)

// ---------------------------------------------------------------- USB에 넣기

static BYTE *read_all(const WCHAR *path, DWORD *size)
{
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFileSize(f, NULL), got = 0;
    BYTE *b = n < 64u << 20 ? HeapAlloc(GetProcessHeap(), 0, n + 1) : NULL;
    if (b && (!ReadFile(f, b, n, &got, NULL) || got != n)) HeapFree(GetProcessHeap(), 0, b), b = NULL;
    CloseHandle(f);
    *size = n;
    return b;
}

static bool ours(const WCHAR *path)
{
    DWORD n;
    BYTE *b = read_all(path, &n);
    bool found = false;
    for (DWORD i = 0; b && !found && i + sizeof MARK <= n; i++) found = !memcmp(b + i, MARK, sizeof MARK - 1);
    HeapFree(GetProcessHeap(), 0, b);
    return found;
}

static bool write_checked(const WCHAR *path)         // 쓰고, 다시 읽어서 같은지 확인
{
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0, n = 0;
    bool ok = WriteFile(f, efi, efi_size, &put, NULL) && put == efi_size && FlushFileBuffers(f);
    DWORD code = GetLastError();
    CloseHandle(f);
    if (!ok) { SetLastError(code); return false; }
    BYTE *b = read_all(path, &n);
    ok = b && n == efi_size && !memcmp(b, efi, n);
    HeapFree(GetProcessHeap(), 0, b);
    if (!ok) SetLastError(ERROR_CRC);
    return ok;
}

static bool install(const struct drive *d)           // 성공하면 true. 취소나 실패는 false
{
    WCHAR dir[40], to[60], temp[60], keep[60];
    swprintf(dir, 40, L"%lsEFI", d->root);
    CreateDirectoryW(dir, NULL);
    swprintf(dir, 40, L"%lsEFI\\BOOT", d->root);
    CreateDirectoryW(dir, NULL);
    swprintf(to, 60, L"%ls\\BOOTX64.EFI", dir);
    swprintf(temp, 60, L"%ls\\SONOGON.NEW", dir);

    bool other = GetFileAttributesW(to) != INVALID_FILE_ATTRIBUTES && !ours(to);
    if (other) {
        TASKDIALOG_BUTTON b[] = {
            { REPLACE, L"계속하기\n원래 부팅 파일은 이름을 바꿔 같은 폴더에 보관합니다." },
            { BACK, L"다른 USB 고르기" },
        };
        if (ask(L"이 USB에는 이미 다른 부팅 파일이 있습니다",
                L"윈도우 설치 USB 같은 것일 수 있습니다. 계속하면 이 USB는 SonogonOS로 켜집니다.",
                NULL, TD_WARNING_ICON, b, 2, TDCBF_CANCEL_BUTTON) != REPLACE) return false;
    }
    if (!write_checked(temp)) {
        DWORD code = GetLastError();
        DeleteFileW(temp);
        failed(L"USB에 쓰지 못했습니다", code);
        return false;
    }
    if (other) {
        int i = 0;
        do swprintf(keep, 60, L"%ls\\BOOTX64.%03d", dir, i++); while (GetFileAttributesW(keep) != INVALID_FILE_ATTRIBUTES && i < 1000);
        if (!MoveFileW(to, keep)) {
            DWORD code = GetLastError();
            DeleteFileW(temp);
            failed(L"원래 부팅 파일을 보관하지 못해서 멈췄습니다", code);
            return false;
        }
    }
    if (!MoveFileExW(temp, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DWORD code = GetLastError();
        if (other) MoveFileW(keep, to);
        DeleteFileW(temp);
        failed(L"USB에 쓰지 못했습니다", code);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- 다시 시작

static bool restart(void)                            // "고급 시작 옵션" 화면으로 다시 시작
{
    WCHAR cmd[MAX_PATH + 40];
    UINT n = GetSystemDirectoryW(cmd, MAX_PATH);
    wcscpy(cmd + n, L"\\shutdown.exe /r /o /t 0");
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return false;
    DWORD code = 1;
    WaitForSingleObject(pi.hProcess, 15000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code == 0 || code == STILL_ACTIVE;
}

static void finish(const struct drive *d)
{
    static const WCHAR usb[] =
        L"1. 아래에서 [지금 다시 시작]을 누르면 파란 화면이 나옵니다.\n"
        L"2. [장치 사용]을 누르고 USB(UEFI: … 또는 USB 이름)를 고릅니다.\n"
        L"3. SonogonOS가 켜집니다. 끝나면 USB를 빼고 다시 켜면 윈도우로 돌아옵니다.\n\n"
        L"[장치 사용]이 없으면 컴퓨터를 켜자마자 F12, F11, F8, Esc 중 하나를 여러 번 눌러 USB를 고르세요. (제조사마다 다름)";
    static const WCHAR secure[] =
        L"이 컴퓨터는 보안 부팅(Secure Boot)이 켜져 있어서, 그대로는 SonogonOS가 켜지지 않습니다.\n\n"
        L"1. [지금 다시 시작] → 파란 화면에서 [문제 해결] → [고급 옵션] → [UEFI 펌웨어 설정] → [다시 시작]\n"
        L"2. 설정 화면에서 Secure Boot를 Disabled로 바꾸고 저장합니다.\n"
        L"3. 다시 켜면서 F12, F11, F8, Esc 중 하나를 눌러 USB를 고릅니다. (제조사마다 다름)\n\n"
        L"중요: 드라이브 암호화(BitLocker)를 쓰는 PC는 이 설정을 바꾸면 윈도우가 복구 키를 물어봅니다. "
        L"먼저 휴대폰 등에서 aka.ms/myrecoverykey 에 들어가 복구 키가 보이는지 확인하세요. "
        L"확인할 수 없으면 바꾸지 마세요. 다 쓴 뒤에는 Secure Boot를 다시 켜 두는 것이 안전합니다.";
    TASKDIALOG_BUTTON b[] = {
        { RESTART, L"지금 다시 시작\n열려 있는 문서를 먼저 저장하세요." },
        { IDCANCEL, L"나중에 하기\nUSB는 다 만들어졌습니다. 언제든 이 USB로 켤 수 있습니다." },
    };
    WCHAR head[80];
    swprintf(head, 80, L"USB(%c:)에 SonogonOS를 넣었습니다", d->root[0]);
    const WCHAR *foot = arm_pc() ? L"이 컴퓨터는 ARM 방식이라 이 USB로 켤 수 없습니다. 인텔/AMD PC에서 써 주세요."
                      : old_bios() ? L"이 컴퓨터는 예전 방식(BIOS)으로 켜져 있어서 USB가 목록에 없을 수 있습니다." : NULL;
    bool lock = secure_boot();
    if (ask(head, lock ? secure : usb, foot, lock ? TD_WARNING_ICON : NULL, b, 2, 0) != RESTART) return;
    if (!restart())
        ask(L"자동으로 다시 시작하지 못했습니다", L"시작 메뉴의 전원 단추에서, 키보드의 Shift를 누른 채 [다시 시작]을 눌러 주세요. 같은 파란 화면이 나옵니다.",
            NULL, TD_WARNING_ICON, NULL, 0, TDCBF_CLOSE_BUTTON);
}

// ---------------------------------------------------------------- 시작

static void not_fat(const struct drive *d)           // 직접 포맷하지 않고, 윈도우의 포맷 창만 열어 줌
{
    WCHAR body[600];
    swprintf(body, 600, L"%c: 드라이브는 %ls 형식입니다. 컴퓨터가 켜질 때는 FAT32 형식만 읽을 수 있습니다.\n\n"
             L"포맷하면 USB 안의 파일이 모두 지워지니 먼저 다른 곳에 옮겨 두세요. 32GB 이하 USB가 가장 쉽습니다.", d->root[0], d->fs);
    TASKDIALOG_BUTTON b[] = {
        { FORMAT, L"윈도우 포맷 창 열기\n파일 시스템을 FAT32로 고르고 [시작]을 누르세요. USB 안의 파일이 모두 지워집니다." },
        { BACK, L"다른 USB 고르기" },
    };
    if (ask(L"이 USB는 그대로 쓸 수 없습니다", body, NULL, TD_WARNING_ICON, b, 2, TDCBF_CANCEL_BUTTON) == FORMAT)
        SHFormatDrive(GetDesktopWindow(), d->root[0] - L'A', SHFMT_ID_DEFAULT, 0);
}

int WINAPI wWinMain(HINSTANCE me, HINSTANCE old, PWSTR args, int show)
{
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(100), RT_RCDATA);
    efi = LockResource(LoadResource(NULL, r));
    efi_size = SizeofResource(NULL, r);

    for (;;) {
        struct drive d[8];
        WCHAR text[8][200];
        TASKDIALOG_BUTTON b[9];
        int n = find_drives(d, 8);
        for (int i = 0; i < n; i++) {
            swprintf(text[i], 200, L"%ls (%c:)에 넣기\n%.1fGB 중 %.1fGB 남음%ls", *d[i].label ? d[i].label : L"USB 드라이브", d[i].root[0],
                     d[i].total / 1073741824.0, d[i].left / 1073741824.0, fat(&d[i]) ? L"" : L", 먼저 포맷해야 합니다");
            b[i] = (TASKDIALOG_BUTTON){ LINK + i, text[i] };
        }
        b[n] = (TASKDIALOG_BUTTON){ RESCAN, L"USB 다시 찾기" };
        int hit = ask(n ? L"어느 USB로 컴퓨터를 켤까요?" : L"USB 메모리를 꽂아 주세요",
                      L"USB에 SonogonOS를 넣은 뒤, 컴퓨터를 다시 시작해 그 USB로 켭니다.\n\n"
                      L"•  USB에 있던 파일은 그대로 남습니다.\n"
                      L"•  하드디스크와 윈도우는 바뀌지 않습니다.\n"
                      L"•  USB를 빼고 다시 켜면 윈도우로 돌아옵니다.",
                      NULL, NULL, b, n + 1, TDCBF_CANCEL_BUTTON);
        if (hit == RESCAN) continue;
        if (hit < LINK || hit >= LINK + n) return 0;
        const struct drive *to = &d[hit - LINK];
        if (!fat(to)) { not_fat(to); continue; }
        if (install(to)) { finish(to); return 0; }
    }
}
