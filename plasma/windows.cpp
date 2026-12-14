// SPDX-License-Identifier: GPL-2.0-or-later
// The display owner alone exchanges serials and UTF-16 values with the kernel.
// HWNDs and window procedures never leave the Windows application.
#include "windows.h"
#include "screen.h"
#include <KGuiItem>
#include <KLineEdit>
#include <KStandardGuiItem>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <algorithm>
#include <array>
#include <memory>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {
using Children = std::array<SfControl,SF_CONTROL_COUNT>;
std::unique_ptr<QApplication> app;
bool retry;

QString text(const SfControl &c)
{
    return QString::fromUtf16(reinterpret_cast<const char16_t *>(c.text));
}

void send(uint32_t window,uint32_t msg,uint32_t key=0,uint32_t param=0)
{
    SfMessage event{window,msg,key,param};
    ioctl(0,SF_DISPLAY_SEND,&event);
}

class Client final : public QWidget {
public:
    SfWindow info{};
    QImage pixels;
    std::array<QWidget *,SF_CONTROL_COUNT> children{};
    std::array<uint32_t,SF_CONTROL_COUNT> tokens{};

    Client() {
        setMinimumSize(160,120-SF_TITLE_HEIGHT);
        setMaximumSize(SF_MAX_WIDTH,SF_MAX_HEIGHT-SF_TITLE_HEIGHT);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (!pixels.isNull()) p.drawImage(0,0,pixels);
        else p.drawText(16,30,QString::fromUtf8(info.text));
    }
    void closeEvent(QCloseEvent *e) override { e->ignore(); send(info.id,0x10); }
    void resizeEvent(QResizeEvent *) override {
        if (width()!=int(info.w) || height()+SF_TITLE_HEIGHT!=int(info.h))
            send(info.id,5,0,(height()<<16)|width());
    }
    void key(QKeyEvent *e,uint32_t msg) {
        uint32_t k=e->key();
        bool extended=false;
        switch (k) {
        case Qt::Key_Left: case Qt::Key_Up: case Qt::Key_Right: case Qt::Key_Down:
            k=37+k-Qt::Key_Left; extended=true; break;
        case Qt::Key_Enter: case Qt::Key_Return: k=13; break;
        case Qt::Key_Backspace: k=8; break;
        case Qt::Key_Escape: k=27; break;
        case Qt::Key_Tab: k=9; break;
        default: if (k>127) return;
        }
        if ((e->modifiers()&Qt::ControlModifier) && k>='A' && k<='Z') k-='A'-1;
        send(info.id,msg,k,1|(((e->nativeScanCode()-8)&127)<<16)|(extended<<24)|
             (e->modifiers().testFlag(Qt::ShiftModifier)<<25));
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter) {
            for (auto *widget:children) {
                auto *button=qobject_cast<QPushButton *>(widget);
                if (button && button->isDefault() && button->isVisible() && button->isEnabled()) {
                    button->click();
                    return;
                }
            }
        }
        key(e,0x100);
    }
    void keyReleaseEvent(QKeyEvent *e) override { key(e,0x101); }
    void mouse(QMouseEvent *e,uint32_t msg) {
        const auto p=e->position().toPoint();
        send(info.id,msg,e->buttons().testFlag(Qt::LeftButton),(uint32_t(p.y())<<16)|(p.x()&65535));
    }
    void mouseMoveEvent(QMouseEvent *e) override { mouse(e,0x200); }
    void mousePressEvent(QMouseEvent *e) override { if (e->button()==Qt::LeftButton) mouse(e,0x201); }
    void mouseReleaseEvent(QMouseEvent *e) override { if (e->button()==Qt::LeftButton) mouse(e,0x202); }

    QWidget *createChild(const SfControl &c) {
        const auto token=c.token;
        if (c.kind==SF_EDIT) {
            auto *field=new KLineEdit(this);
            field->setMaxLength(SF_CONTROL_TEXT-1);
            field->setReadOnly(c.style&0x800);
            if (c.style&0x20) field->setEchoMode(QLineEdit::Password);
            connect(field,&QLineEdit::textChanged,this,[this,token](const QString &s) {
                SfNotification event{info.id,info.controls,{}};
                event.control.token=token;
                event.control.kind=SF_EDIT;
                std::copy_n(s.utf16(),qMin<qsizetype>(s.size(),SF_CONTROL_TEXT-1),event.control.text);
                if (ioctl(0,SF_DISPLAY_NOTIFY,&event)<0) retry=true;
            });
            return field;
        }
        if (c.kind==SF_STATIC) {
            auto *label=new QLabel(this);
            label->setTextFormat(Qt::PlainText);
            label->setWordWrap(true);
            return label;
        }
        QAbstractButton *button;
        switch (c.style&15) {
        case 2: case 3: case 5: case 6: {
            auto *check=new QCheckBox(this);
            check->setTristate((c.style&15)>=5);
            button=check;
            break;
        }
        case 4: case 9: button=new QRadioButton(this); break;
        default: {
            auto *push=new QPushButton(this);
            push->setDefault((c.style&15)==1);
            button=push;
        }
        }
        connect(button,&QAbstractButton::clicked,this,[this,button,token](bool checked) {
            SfNotification event{info.id,info.controls,{}};
            event.control.token=token;
            event.control.kind=SF_BUTTON;
            event.control.checked=checked;
            auto *check=qobject_cast<QCheckBox *>(button);
            if (check && check->checkState()==Qt::PartiallyChecked) event.control.checked=2;
            if (ioctl(0,SF_DISPLAY_NOTIFY,&event)<0) retry=true;
        });
        return button;
    }
    void updateChildren(const Children &list) {
        for (size_t i=0;i<list.size();i++) {
            const auto &c=list[i];
            auto *&widget=children[i];
            if (tokens[i]!=c.token) {
                delete widget;
                widget=c.token?createChild(c):nullptr;
                tokens[i]=c.token;
            }
            if (!widget) continue;
            QSignalBlocker block(widget);
            widget->setGeometry(c.x,c.y,c.w,c.h);
            widget->setEnabled(!(c.style&0x08000000));
            if (auto *button=qobject_cast<QAbstractButton *>(widget)) {
                button->setText(text(c));
                if (auto *check=qobject_cast<QCheckBox *>(button))
                    check->setCheckState(c.checked==2?Qt::PartiallyChecked:c.checked?Qt::Checked:Qt::Unchecked);
                else button->setChecked(c.checked);
            } else if (auto *edit=qobject_cast<KLineEdit *>(widget)) {
                if (edit->text()!=text(c)) edit->setText(text(c));
            } else if (auto *label=qobject_cast<QLabel *>(widget)) label->setText(text(c));
            widget->setVisible(c.style&0x10000000);
        }
    }
};

QHash<uint32_t,QPointer<QWidget>> windows;
void dialog(const SfWindow &w,const SfControl &c) {
    using Box=QMessageBox;
    auto *box=new Box(windows.value(w.owner));
    windows.insert(w.id,box);
    box->setWindowTitle(QString::fromUtf8(w.title));
    box->setTextFormat(Qt::PlainText);
    box->setText(text(c));
    box->setWindowModality(w.owner?Qt::WindowModal:Qt::NonModal);
    switch (c.style&0xf0) {
    case 0x10: box->setIcon(Box::Critical); break;
    case 0x20: box->setIcon(Box::Question); break;
    case 0x30: box->setIcon(Box::Warning); break;
    case 0x40: box->setIcon(Box::Information); break;
    }
    static constexpr Box::StandardButton buttons[]={Box::NoButton,Box::Ok,Box::Cancel,Box::Abort,
        Box::Retry,Box::Ignore,Box::Yes,Box::No,Box::NoButton,Box::NoButton,Box::Retry,Box::Ignore};
    static constexpr int types[][3]={{1},{1,2},{3,4,5},{6,7,2},{6,7},{4,2},{2,10,11}};
    auto &ids=types[qMin(c.style&15,6u)];
    QHash<QAbstractButton *,int> results;
    for (int i=0;i<3 && ids[i];i++) {
        auto *button=box->addButton(buttons[ids[i]]);
        results.insert(button,ids[i]);
        if (ids[i]==1) KGuiItem::assign(button,KStandardGuiItem::ok());
        if (ids[i]==2) KGuiItem::assign(button,KStandardGuiItem::cancel());
        if (ids[i]==10) button->setText(QStringLiteral("Try Again"));
        if (ids[i]==11) button->setText(QStringLiteral("Continue"));
        if (i==int((c.style>>8)&3)) box->setDefaultButton(button);
    }
    QObject::connect(box,&QDialog::finished,box,[box,results,id=w.id](int) {
        send(id,0x111,results.value(box->clickedButton(),2));
    });
    box->show();
}
}

void sync_windows() {
    SfWindow list[SF_WIN_COUNT];
    int n=ioctl(0,SF_DISPLAY_LIST,list);
    if (n<0) return;
    if (n && !app) {
        static int argc=1;
        static char name[]="sf-win32";
        static char *argv[]={name,nullptr};
        app=std::make_unique<QApplication>(argc,argv);
        app->setQuitOnLastWindowClosed(false);
    }
    for (auto it=windows.begin();it!=windows.end();) {
        if (std::none_of(list,list+n,[&](const auto &w) { return w.id==it.key(); })) {
            delete it.value().data();
            it=windows.erase(it);
        } else ++it;
    }
    for (int i=0;i<n;i++) {
        const auto &w=list[i];
        auto *widget=windows.value(w.id).data();
        if (qobject_cast<QMessageBox *>(widget)) continue;
        auto *client=static_cast<Client *>(widget);
        Children controls{};
        bool changed=w.controls && (!client || client->info.controls!=w.controls);
        if (changed) {
            SfChildren request{w.id,w.controls,uintptr_t(controls.data())};
            if (ioctl(0,SF_DISPLAY_CHILDREN,&request)<0) { retry=true; continue; }
            if (controls[0].kind==SF_DIALOG) { dialog(w,controls[0]); continue; }
        }
        if (!client) {
            client=new Client;
            windows.insert(w.id,client);
            client->resize(w.w,w.h-SF_TITLE_HEIGHT);
            fprintf(stderr,"[sf-display] Win32 %s\n",w.title);
        }
        if (!w.revision) client->pixels=QImage();
        else if (w.revision!=client->info.revision) {
            QImage surface(w.w,w.h-SF_TITLE_HEIGHT,QImage::Format_RGB32);
            SfSurface request{w.id,w.revision,w.w,w.h-SF_TITLE_HEIGHT,uintptr_t(surface.bits())};
            if (surface.isNull() || ioctl(0,SF_DISPLAY_SURFACE,&request)<0) { retry=true; continue; }
            client->pixels=surface;
        }
        client->info=w;
        client->setWindowTitle(QString::fromUtf8(w.title));
        if (changed) client->updateChildren(controls);
        if (!widget) client->show();
        client->update();
    }
}

void process_windows() {
    if (retry) { retry=false; sync_windows(); }
    if (app) app->processEvents();
}

void close_windows() {
    for (auto id:windows.keys()) send(id,0x10);
    SfWindow list[SF_WIN_COUNT];
    for (int i=0;i<50 && ioctl(0,SF_DISPLAY_LIST,list)>0;i++) usleep(20000);
    for (auto &w:windows) delete w.data();
    windows.clear();
    app.reset();
}
