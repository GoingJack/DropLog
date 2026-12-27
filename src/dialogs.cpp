#include "dialogs.h"

#include "art.h"
#include "desktop.h"
#include "widgets.h"

#include <QApplication>
#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QGridLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStandardPaths>
#include <QUrl>

namespace dl
{
namespace
{
using art::Symbol;

QLabel *note(const QString &text, int size = 13, const QString &color = "#aab9d5")
{
    auto *l = label(text, size, color);
    l->setWordWrap(true);
    return l;
}

QPushButton *action(const QString &title, const QString &style = {})
{
    auto *button = new QPushButton(title);
    button->setObjectName(style);
    button->setCursor(Qt::PointingHandCursor);
    button->setAutoDefault(false);
    return button;
}

QHBoxLayout *heading(Symbol glyph, const QString &title, const QColor &ink)
{
    auto *row = new QHBoxLayout;
    row->setSpacing(9);
    auto *image = new QLabel;
    image->setPixmap(art::icon(glyph, ink, 22).pixmap(QSize(22, 22), 3));
    row->addWidget(image);
    row->addWidget(label(title, 19, "#f3f6ff", QFont::DemiBold));
    row->addStretch();
    return row;
}

QPushButton *addButtons(QVBoxLayout *box, QDialog *dialog, const QString &text, bool destructive = false)
{
    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    row->addStretch();
    auto *cancel = action("取消");
    auto *ok = action(text, destructive ? "destructive" : "primary");
    cancel->setFixedWidth(84);
    ok->setFixedWidth(98);
    cancel->setDefault(destructive);
    ok->setDefault(!destructive);
    QObject::connect(cancel, &QPushButton::clicked, dialog, &QDialog::reject);
    row->addWidget(cancel);
    row->addWidget(ok);
    box->addSpacing(6);
    box->addLayout(row);
    return ok;
}

class Toggle final : public QCheckBox
{
  public:
    explicit Toggle(const QString &title) : QCheckBox(title)
    {
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(32);
    }

  protected:
    bool hitButton(const QPoint &pt) const override { return rect().contains(pt); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QColor("#e7ecfd"));
        p.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, text());
        const QRect track(width() - 40, 5, 39, 22);
        p.setPen(hasFocus() ? QPen(QColor("#bbccff"), 1.5) : QPen(Qt::NoPen));
        p.setBrush(QColor(isChecked() ? "#526ae7" : underMouse() ? "#52607e" : "#3a455e"));
        p.drawRoundedRect(track, 11, 11);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#f1f4ff"));
        p.drawEllipse(QRect(track.left() + (isChecked() ? 20 : 3), track.top() + 3, 16, 16));
    }
};
} // namespace

KeyDialog::KeyDialog(const QByteArray &key, bool directConnection, QWidget *parent) : QDialog(parent)
{
    setWindowTitle("DropLog · 密钥与连接");
    setObjectName("keyDialog");
    setFixedWidth(478);
    auto *box = new QVBoxLayout(this);
    const bool shortScreen = parent && parent->screen()->availableGeometry().height() < 475;
    box->setContentsMargins(24, shortScreen ? 10 : 22, 24, shortScreen ? 10 : 21);
    box->setSpacing(shortScreen ? 5 : 11);
    box->addLayout(heading(Symbol::Key, "连接 PUBG API", "#a9baff"));
    box->addWidget(note("密钥仅供本次运行使用，关闭应用后不会保存。"));
    auto *row = new QHBoxLayout;
    row->addWidget(label("API Key", 14, "#e9edfc", QFont::DemiBold));
    row->addStretch();
    auto *obtain = action("申请密钥 ↗", "link");
    obtain->setFont(uiFont(13));
    row->addWidget(obtain);
    connect(obtain, &QPushButton::clicked, this,
            [] { QDesktopServices::openUrl(QUrl("https://developer.pubg.com/")); });
    box->addSpacing(3);
    box->addLayout(row);
    m_key = new QLineEdit;
    m_key->setObjectName("apiKey");
    m_key->setAccessibleName("API Key");
    m_key->setEchoMode(QLineEdit::Password);
    m_key->setPlaceholderText("粘贴 API Key");
    m_key->setMaxLength(4096);
    m_key->setText(QString::fromUtf8(key));
    m_key->setClearButtonEnabled(true);
    m_key->setFixedHeight(42);
    m_key->selectAll();
    box->addWidget(m_key);
    auto *error = note("密钥包含空格或换行，请检查后重试。", 12, "#ffa2a6");
    error->hide();
    box->addWidget(error);
    connect(m_key, &QLineEdit::textChanged, error, &QWidget::hide);
    box->addWidget(note("清空后点击「应用」，可切换到离线浏览。", 12));
    auto *divider = new QFrame;
    divider->setObjectName("rule");
    divider->setFixedHeight(1);
    box->addSpacing(3);
    box->addWidget(divider);
    m_direct = new Toggle("直连官方 API");
    m_direct->setObjectName("direct");
    m_direct->setChecked(directConnection);
    box->addWidget(m_direct);
    box->addWidget(note("默认跟随系统代理。开启直连后，查询将跳过系统代理。", 12));
    auto *ok = addButtons(box, this, "应用");
    connect(ok, &QPushButton::clicked, this, [this, error] {
        const auto key = value();
        if (key.contains(' ') || key.contains('\r') || key.contains('\n') || key.contains('\t')) {
            error->show();
            m_key->setFocus();
            return;
        }
        accept();
    });
    m_key->setFocus();
    setTabOrder(m_key, obtain);
    setTabOrder(obtain, m_direct);
    darkTitleBar(this);
}

QByteArray KeyDialog::value() const
{
    auto token = m_key->text().trimmed();
    if (token.startsWith("Bearer ", Qt::CaseInsensitive))
        token = token.mid(7).trimmed();
    return token.toUtf8();
}

bool KeyDialog::direct() const
{
    return m_direct->isChecked();
}

bool confirmRemoval(QWidget *parent, const Player &profile)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("DropLog · 删除档案");
    dialog.setFixedWidth(436);
    auto *col = new QVBoxLayout(&dialog);
    col->setContentsMargins(24, 22, 24, 20);
    col->setSpacing(13);
    col->addLayout(heading(Symbol::Delete, "删除本地档案？", "#ff94a8"));
    col->addWidget(note(QString("将删除 %1 上 %2 的 %3 场本地记录。")
                            .arg(platformLabel(profile.platform), profile.name)
                            .arg(profile.count),
                        14, "#e5eafd"));
    col->addWidget(note("此操作无法撤销，超过 14 天的对局可能无法重新获取。已导出的 CSV 文件会保留。"));
    auto *ok = addButtons(col, &dialog, "删除", true);
    QObject::connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
    darkTitleBar(&dialog);
    return dialog.exec() == QDialog::Accepted;
}

void showGuide(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("DropLog · 使用说明");
    dialog.setObjectName("guide");
    dialog.setFixedWidth(570);
    auto *box = new QVBoxLayout(&dialog);
    box->setContentsMargins(22, 19, 22, 18);
    box->setSpacing(12);
    auto *top = new QHBoxLayout;
    auto *logo = new QLabel;
    auto mark = art::mark(102);
    mark.setDevicePixelRatio(3);
    logo->setPixmap(mark);
    top->addWidget(logo);
    top->addSpacing(4);
    top->addWidget(label("DropLog", 21, "#f2f5ff", QFont::DemiBold));
    top->addWidget(label("v" DROPLOG_VERSION, 13, "#a8b8d6"));
    top->addStretch();
    box->addLayout(top);

    auto *scroller = new QScrollArea;
    scroller->setWidgetResizable(true);
    scroller->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *body = new QWidget;
    body->setMinimumWidth(0);
    auto *col = new QVBoxLayout(body);
    col->setContentsMargins(0, 3, 12, 3);
    col->setSpacing(10);
    auto section = [&](const QString &name, const QString &body) {
        col->addWidget(label(name, 15, "#e9eeff", QFont::DemiBold));
        col->addWidget(note(body));
        col->addSpacing(3);
    };
    section("查询与保存", "选择平台，输入游戏昵称后按回车。首次查询需要个人 API Key。官方提供近 14 "
                          "天的单局数据，定期刷新可以在本机积累更早的记录。右键档案可置顶或删除。");
    section("查看战绩", "点击队友昵称查看对方战绩，点击同队场次只看共同对局。统计随筛选更新。点击柱形图可"
                        "定位对局，双击记录可打开详情。离线示例只显示虚构数据。");
    col->addWidget(label("快捷键", 15, "#e9eeff", QFont::DemiBold));
    auto *keys = new QGridLayout;
    keys->setVerticalSpacing(7);
    keys->setHorizontalSpacing(12);
    const QList<QPair<QString, QString>> shortcuts{
        {"Ctrl + K", "搜索玩家"}, {"Ctrl + ,", "连接设置"},  {"Alt + ←", "返回上一位玩家"},
        {"F5", "刷新档案"},       {"Enter", "查看选中对局"}, {"Ctrl + C", "复制对局 ID"},
        {"Ctrl + E", "导出 CSV"}, {"Esc", "停止同步"}};
    for (int i = 0; i < shortcuts.size(); ++i) {
        const auto &entry = shortcuts[i];
        auto *key = new QLabel(entry.first);
        key->setFont(uiFont(12, QFont::Medium, true));
        key->setObjectName("hotkey");
        keys->addWidget(key, i / 2, 2 * (i % 2), Qt::AlignLeft);
        keys->addWidget(label(entry.second, 13, "#c4cfe6"), i / 2, 2 * (i % 2) + 1);
    }
    col->addLayout(keys);
    col->addSpacing(7);
    col->addWidget(note("DropLog 为非官方开源项目，与 KRAFTON 无隶属关系。动态链接 Qt（LGPL "
                        "v3），许可详见 THIRD_PARTY.md。",
                        12, "#9aa9c4"));
    col->addWidget(note("PUBG, PLAYERUNKNOWN’S BATTLEGROUNDS and all related logos are trademarks of "
                        "PUBG Corporation or its affiliates.",
                        12, "#9aa9c4"));
    col->addStretch();
    scroller->setWidget(body);
    box->addWidget(scroller, 1);

    auto *bottom = new QHBoxLayout;
    auto *folder = action("打开档案目录 ↗", "link");
    const auto archive = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    folder->setToolTip(QDir::toNativeSeparators(archive));
    QObject::connect(folder, &QPushButton::clicked, &dialog,
                     [archive] { QDesktopServices::openUrl(QUrl::fromLocalFile(archive)); });
    bottom->addWidget(folder);
    bottom->addStretch();
    auto *close = action("关闭", "primary");
    close->setFixedWidth(88);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    bottom->addWidget(close);
    box->addLayout(bottom);
    dialog.resize(570, qBound(310, parent->screen()->availableGeometry().height() - 78, 570));
    darkTitleBar(&dialog);
    dialog.exec();
}
} // namespace dl
