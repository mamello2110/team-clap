// KDE의 설정 화면(KCM) 하나를 위젯으로 만들어 줌. 우리 설정 앱(layer/usr/lib/sonogon/settings)이 ctypes로 불러 자기 창 안에 넣음.
// '적용' 단추는 화면마다 필요한 것만 보임. 값의 저장과 관리자 확인은 KDE의 코드가 그대로 함.
#include <KCModule>
#include <KCModuleLoader>
#include <KPluginMetaData>
#include <QHBoxLayout>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace
{
struct Panel : QWidget {
    KCModule *kcm;
    QPushButton *defaults, *reset, *apply;
    bool dirty = false;

    Panel(const KPluginMetaData &data, QWidget *parent)
        : QWidget(parent)
    {
        auto *box = new QVBoxLayout(this);
        box->setContentsMargins(0, 0, 0, 0);
        kcm = KCModuleLoader::loadModule(data, this);
        box->addWidget(kcm->widget(), 1);
        auto *line = new QHBoxLayout;
        line->setContentsMargins(0, 8, 14, 0);
        line->addWidget(defaults = new QPushButton(QStringLiteral("기본값으로")));
        line->addStretch();
        line->addWidget(reset = new QPushButton(QStringLiteral("되돌리기")));
        line->addWidget(apply = new QPushButton(QStringLiteral("적용")));
        box->addLayout(line);
        connect(defaults, &QPushButton::clicked, kcm, &KCModule::defaults);
        connect(reset, &QPushButton::clicked, kcm, &KCModule::load);
        connect(apply, &QPushButton::clicked, kcm, &KCModule::save);
        connect(kcm, &KCModule::needsSaveChanged, this, [this] { show_state(); });
        connect(kcm, &KCModule::representsDefaultsChanged, this, [this] { show_state(); });
        kcm->load();
        // 열자마자 '바뀜'이라고 하는 화면이 있음(맞춤법, 웹 검색 줄임말 등). 사용자가 건드리기 전이면 바뀌지 않은 것으로 함
        QTimer::singleShot(400, this, [this] {
            if (kcm->needsSave()) {
                kcm->setNeedsSave(false);
            }
        });
        show_state();
    }

    void show_state()
    {
        dirty = kcm->needsSave();
        const auto b = kcm->buttons();
        const bool applies = b & KCModule::Apply;
        apply->setVisible(applies);
        reset->setVisible(applies);
        defaults->setVisible(b & KCModule::Default);
        apply->setEnabled(dirty);
        reset->setEnabled(dirty);
        defaults->setEnabled(!kcm->representsDefaults());
    }
};
}

extern "C" {
// 없는 화면이면 0. 부모가 지워질 때 함께 지워짐
__attribute__((visibility("default"))) void *sonogon_kcm(const char *id, void *parent)
{
    for (const char *place : {"plasma/kcms/systemsettings", "plasma/kcms/systemsettings_qwidgets", "plasma/kcms/kinfocenter", "plasma/kcms"}) {
        const KPluginMetaData data(QLatin1String(place) + QLatin1Char('/') + QLatin1String(id));
        if (data.isValid()) {
            return static_cast<QWidget *>(new Panel(data, static_cast<QWidget *>(parent)));
        }
    }
    return nullptr;
}
__attribute__((visibility("default"))) int sonogon_kcm_dirty(void *p) { return static_cast<Panel *>(static_cast<QWidget *>(p))->dirty; }
__attribute__((visibility("default"))) void sonogon_kcm_save(void *p) { static_cast<Panel *>(static_cast<QWidget *>(p))->kcm->save(); }
}
