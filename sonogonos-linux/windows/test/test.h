// 시험용 흉내: wine에는 UEFI와 디스크 정보가 없으므로, 폴더와 파일로 대신합니다. 진짜 SonogonOS.exe에는 들어가지 않습니다.
#define ISO_HOST L"127.0.0.1"
#define ISO_PATH L"/iso"
#define CHROME_HOST L"127.0.0.1"
#define CHROME_PATH L"/chrome"
#define HTTP_PORT 8099
#define HTTP_FLAGS 0
struct place;
struct esp;
static bool is_uefi(void);
static bool is_x64(void);
static void look(struct place *p);
static bool find_esp(struct esp *e);
static DWORD get_var(const WCHAR *name, void *data, DWORD room);
static bool set_var(const WCHAR *name, const void *data, DWORD size);
