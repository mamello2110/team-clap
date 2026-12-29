#include "fs.h"
#include "wm.h"

int fs_count;
struct file *fs_files[FILES_MAX];

struct file *fs_find(const char *name)
{
    for (int i = 0; i < fs_count; i++)
        if (!strcmp(fs_files[i]->name, name)) return fs_files[i];
    return NULL;
}

bool fs_write(const char *name, const void *data, u32 size)
{
    if (!*name) return false;
    struct file *f = fs_find(name);
    if (!f && fs_count == FILES_MAX) return false;
    u8 *copy = kmalloc(size);
    if (!copy) return false;
    memcpy(copy, data, size);
    if (!f) {
        if (!(f = kmalloc(sizeof *f))) { kfree(copy); return false; }
        strcopy(f->name, name, NAME_MAX);
        int at = fs_count++;
        for (; at > 0 && strcmp(fs_files[at - 1]->name, f->name) > 0; at--) fs_files[at] = fs_files[at - 1];
        fs_files[at] = f;
    }
    kfree(f->data);
    f->data = copy;
    f->size = size;
    time_now(&f->when);
    wm_files_changed();
    return true;
}

bool fs_delete(const char *name)
{
    for (int i = 0; i < fs_count; i++) {
        struct file *f = fs_files[i];
        if (strcmp(f->name, name)) continue;
        fs_count--;
        memmove(&fs_files[i], &fs_files[i + 1], (fs_count - i) * sizeof *fs_files);
        kfree(f->data);
        kfree(f);
        wm_files_changed();
        return true;
    }
    return false;
}

void fs_init(void)
{
    static const char hello[] =
        "SonogonOS에 오신 것을 환영합니다!\n\n"
        "이 운영체제는 부트로더부터 창, 마우스, 글자까지\n"
        "전부 직접 만들었습니다. 윈도우도 리눅스도 아닙니다.\n\n"
        "해 볼 만한 것\n"
        "• 창의 제목줄을 끌어서 옮기고, 오른쪽 아래를 끌어 크기를 바꿔 보세요.\n"
        "• 한/영 키, 오른쪽 Alt, Shift+Space로 한글과 영어를 바꿉니다.\n"
        "  작업표시줄의 '한' / 'A'를 눌러도 됩니다.\n"
        "• 터미널을 열고 help를 입력해 보세요.\n"
        "• 그림판에서 그린 그림을 저장하면 바탕화면에 나타납니다.\n\n"
        "알아 둘 것\n"
        "저장한 파일은 메모리에만 있어서 전원을 끄면 사라집니다.\n";
    static const char todo[] =
        "다음에 만들 것\n\n"
        "[ ] 디스크에 파일 저장\n"
        "[ ] 인터넷 연결\n"
        "[ ] 소리\n"
        "[ ] 프로그램을 따로 설치하기\n";
    fs_write("환영합니다.txt", hello, sizeof hello - 1);
    fs_write("할 일.txt", todo, sizeof todo - 1);
}
