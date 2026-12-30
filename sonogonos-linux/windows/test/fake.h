static ULONGLONG env(const WCHAR *name, int radix)
{
    WCHAR v[64] = L"";
    GetEnvironmentVariableW(name, v, 64);
    return _wcstoui64(v, NULL, radix);
}
static bool is_uefi(void) { return !env(L"T_BIOS", 10); }
static bool is_x64(void) { return !env(L"T_ARM", 10); }
static void look(struct place *p)
{
    if (p->root[0] != 'C') return;
    p->serial = env(L"T_SERIAL", 16);
    p->left = env(L"T_LEFT", 10) * GB;
    p->locked = env(L"T_LOCKED", 10);
    p->plain = !p->locked;
    p->internal = true;
}
static bool find_esp(struct esp *e)
{
    WCHAR id[40] = L"";
    GetEnvironmentVariableW(L"T_ESP", e->root, 80);
    GetEnvironmentVariableW(L"T_ID", id, 40);
    e->number = 1;
    e->start = env(L"T_START", 10);
    e->length = env(L"T_LENGTH", 10);
    e->left = env(L"T_ESPLEFT", 10) * MB;
    return !IIDFromString(id, &e->id);
}
static void var_path(WCHAR *path, const WCHAR *name) { GetEnvironmentVariableW(L"T_VARS", path, 200); wcscat(path, name); }
static DWORD get_var(const WCHAR *name, void *data, DWORD room)
{
    WCHAR path[MAX_PATH];
    DWORD got = 0;
    var_path(path, name);
    HANDLE h = CreateFileW(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { SetLastError(ERROR_ENVVAR_NOT_FOUND); return 0; }
    if (GetFileSize(h, NULL) > room) SetLastError(ERROR_INSUFFICIENT_BUFFER);
    else ReadFile(h, data, room, &got, NULL);
    CloseHandle(h);
    return got;
}
static bool set_var(const WCHAR *name, const void *data, DWORD size)
{
    WCHAR path[MAX_PATH];
    DWORD put;
    var_path(path, name);
    if (!size) return DeleteFileW(path);
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, data, size, &put, NULL) && put == size;
    CloseHandle(h);
    return ok;
}
