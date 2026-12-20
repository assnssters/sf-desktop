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
#include <QFileDialog>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QTabBar>
#include <QTimer>
#include <QTreeWidget>
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <sys/ioctl.h>
#include <unistd.h>

extern int display_tty_fd;
namespace {
using Children = std::array<SfControl,SF_CONTROL_COUNT>;
bool retry;

QString text(const SfControl &c)
{
    return QString::fromUtf16(reinterpret_cast<const char16_t *>(c.text));
}

void send(uint32_t window,uint32_t msg,uint32_t key=0,uint32_t param=0)
{
    SfMessage event{window,msg,key,param};
    ioctl(display_tty_fd,SF_DISPLAY_SEND,&event);
}

QString string(const uint16_t *p) { return QString::fromUtf16(reinterpret_cast<const char16_t *>(p)); }
QIcon icon(const SfRow &row) {
    if (!(row.flags&SF_ICON)) return QIcon::fromTheme(QStringLiteral("application-x-executable"));
    QImage img(reinterpret_cast<const uchar *>(row.argb),SF_ICON_SIZE,SF_ICON_SIZE,QImage::Format_ARGB32);
    return QIcon(QPixmap::fromImage(img.copy()));
}

class Client final : public QWidget {
public:
    SfWindow info{};
    QImage pixels;
    std::array<QWidget *,SF_CONTROL_COUNT> children{};
    std::array<uint32_t,SF_CONTROL_COUNT> tokens{};
    std::array<std::unique_ptr<SfItems>,SF_CONTROL_COUNT> models;
    int menuHeight=0;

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
        for (auto *widget:children)
            if (auto *bar=qobject_cast<QMenuBar *>(widget)) bar->resize(width(),menuHeight);
        if (width()!=int(info.w) || height()+SF_TITLE_HEIGHT!=int(info.h) || menuHeight)
            send(info.id,5,0,(qMax(120-SF_TITLE_HEIGHT,height()-menuHeight)<<16)|width());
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

    void edited(uint32_t token,const QString &s) {
        SfNotification event{info.id,info.controls,{}};
        event.control.token=token;
        event.control.kind=SF_EDIT;
        std::copy_n(s.utf16(),qMin<qsizetype>(s.size(),SF_CONTROL_TEXT-1),event.control.text);
        if (ioctl(display_tty_fd,SF_DISPLAY_NOTIFY,&event)<0) retry=true;
    }
    void selected(uint32_t token,int row,bool activate) {
        SfNotification event{info.id,info.controls,{}};
        event.control.token=token;
        event.control.kind=SF_LISTVIEW;
        event.control.checked=uint32_t(row+1)|(activate?SF_LIST_ACTIVATE:0);
        if (ioctl(display_tty_fd,SF_DISPLAY_NOTIFY,&event)<0) retry=true;
    }
    void populateMenu(QMenuBar *bar,const SfItems &model) {
        const auto old=bar->findChildren<QMenu *>(Qt::FindDirectChildrenOnly);
        bar->clear();
        qDeleteAll(old);
        std::array<QMenu *,9> parents{};
        for (unsigned i=0;i<model.count;i++) {
            const auto &row=model.rows[i];
            unsigned depth=row.flags>>16;
            if (depth>=parents.size() || (depth && !parents[depth-1])) continue;
            QMenu *parent=depth?parents[depth-1]:nullptr;
            QString title=string(row.text[0]);
            if (row.flags&SF_POPUP) {
                parents[depth]=parent?parent->addMenu(title):bar->addMenu(title);
                continue;
            }
            if (row.flags&SF_SEPARATOR) { if (parent) parent->addSeparator(); continue; }
            QAction *action=parent?parent->addAction(title):bar->addAction(title);
            action->setEnabled(!(row.flags&SF_DISABLED));
            if (row.flags&SF_CHECKED) { action->setCheckable(true); action->setChecked(true); }
            connect(action,&QAction::triggered,this,[this,id=row.id] { send(info.id,0x111,id); });
        }
    }
    void updateModel(QWidget *widget,const SfControl &c,size_t slot) {
        auto items=std::make_unique<SfItems>();
        SfItemRequest request{info.id,info.controls,c.token,0,uintptr_t(items.get())};
        if (ioctl(display_tty_fd,SF_DISPLAY_ITEMS,&request)<0) { retry=true; return; }
        if (items->count>SF_ROWS || items->columns>SF_COLS) return;
        const bool changed=!models[slot] || memcmp(models[slot].get(),items.get(),
            offsetof(SfItems,rows)+items->count*sizeof(SfRow));
        int selected=c.checked && c.checked<=items->count?int(c.checked-1):-1;
        if (auto *bar=qobject_cast<QMenuBar *>(widget)) {
            if (changed) populateMenu(bar,*items);
        } else if (auto *tab=qobject_cast<QTabBar *>(widget)) {
            if (changed) {
                while (tab->count()) tab->removeTab(tab->count()-1);
                for (unsigned i=0;i<items->count;i++) tab->addTab(string(items->rows[i].text[0]));
            }
            tab->setCurrentIndex(items->count?(c.checked<items->count?int(c.checked):0):-1);
        } else if (auto *tree=qobject_cast<QTreeWidget *>(widget)) {
            if (changed) {
                tree->clear();
                QStringList labels;
                for (unsigned j=0;j<items->columns;j++) labels<<string(items->titles[j]);
                tree->setColumnCount(qMax(1u,items->columns));
                tree->setHeaderHidden(!items->columns);
                tree->setHeaderLabels(labels);
                for (unsigned j=0;j<items->columns;j++) tree->setColumnWidth(j,qMin(1920u,items->widths[j]));
                for (unsigned i=0;i<items->count;i++) {
                    const auto &row=items->rows[i];
                    QStringList cells;
                    for (unsigned j=0;j<qMax(1u,items->columns);j++) cells<<string(row.text[j]);
                    auto *item=new QTreeWidgetItem(tree,cells);
                    item->setIcon(0,icon(row));
                }
            }
            tree->setCurrentItem(tree->topLevelItem(selected));
        } else if (auto *list=qobject_cast<QListWidget *>(widget)) {
            if (changed) {
                list->clear();
                for (unsigned i=0;i<items->count;i++) {
                    const auto &row=items->rows[i];
                    auto *item=new QListWidgetItem(icon(row),string(row.text[0]),list);
                    item->setToolTip(string(row.text[1]).toHtmlEscaped());
                }
            }
            list->setCurrentRow(selected);
        }
        models[slot]=std::move(items);
    }
    QWidget *createChild(const SfControl &c) {
        const auto token=c.token;
        if (c.kind==SF_MENU) {
            auto *bar=new QMenuBar(this);
            bar->setNativeMenuBar(false);
            return bar;
        }
        if (c.kind==SF_STATUS) return new QStatusBar(this);
        if (c.kind==SF_TRACKBAR) {
            auto *slider=new QSlider(c.style&2?Qt::Vertical:Qt::Horizontal,this);
            slider->setInvertedAppearance(c.style&2);
            if (c.style&1) slider->setTickPosition(c.style&8?QSlider::TicksBothSides:QSlider::TicksBelow);
            connect(slider,&QSlider::valueChanged,this,[this,token](int value) {
                SfNotification event{info.id,info.controls,{}};
                event.control.token=token; event.control.kind=SF_TRACKBAR; event.control.checked=value;
                if (ioctl(display_tty_fd,SF_DISPLAY_NOTIFY,&event)<0) retry=true;
            });
            return slider;
        }
        if (c.kind==SF_TAB) {
            auto *tab=new QTabBar(this);
            tab->setExpanding(false);
            connect(tab,&QTabBar::currentChanged,this,[this,token](int index) {
                if (index<0) return;
                SfNotification event{info.id,info.controls,{}};
                event.control.token=token; event.control.kind=SF_TAB; event.control.checked=index;
                if (ioctl(display_tty_fd,SF_DISPLAY_NOTIFY,&event)<0) retry=true;
            });
            return tab;
        }
        if (c.kind==SF_LISTVIEW) {
            if ((c.style&3)==1) {
                auto *tree=new QTreeWidget(this);
                tree->setRootIsDecorated(false);
                tree->setUniformRowHeights(true);
                tree->setSelectionMode(QAbstractItemView::SingleSelection);
                connect(tree,&QTreeWidget::currentItemChanged,this,[this,tree,token](QTreeWidgetItem *item) {
                    selected(token,tree->indexOfTopLevelItem(item),false);
                });
                connect(tree,&QTreeWidget::itemActivated,this,[this,tree,token](QTreeWidgetItem *item) {
                    selected(token,tree->indexOfTopLevelItem(item),true);
                });
                return tree;
            }
            auto *list=new QListWidget(this);
            bool large=(c.style&3)==0;
            if (large) {
                list->setViewMode(QListView::IconMode);
                list->setMovement(QListView::Static);
                list->setResizeMode(QListView::Adjust);
                list->setGridSize(QSize(150,88));
                list->setWordWrap(true);
            } else if ((c.style&3)==2) {
                list->setFlow(QListView::LeftToRight);
                list->setWrapping(true);
            }
            list->setIconSize(large?QSize(32,32):QSize(16,16));
            list->setSpacing(4);
            connect(list,&QListWidget::currentRowChanged,this,[this,token](int row) { selected(token,row,false); });
            connect(list,&QListWidget::itemActivated,this,[this,list,token](QListWidgetItem *item) {
                selected(token,list->row(item),true);
            });
            return list;
        }
        if (c.kind==SF_EDIT) {
            if ((c.style&4) && !(c.style&0x20)) { // ES_MULTILINE
                auto *field=new QPlainTextEdit(this);
                field->setReadOnly(c.style&0x800);
                connect(field,&QPlainTextEdit::textChanged,this,[this,field,token] {
                    const QString value=field->toPlainText();
                    if (value.size()>=SF_CONTROL_TEXT) {
                        QSignalBlocker block(field);
                        field->undo();
                        QApplication::beep();
                    } else edited(token,value);
                });
                return field;
            }
            auto *field=new KLineEdit(this);
            field->setMaxLength(SF_CONTROL_TEXT-1);
            field->setReadOnly(c.style&0x800);
            if (c.style&0x20) field->setEchoMode(QLineEdit::Password);
            connect(field,&QLineEdit::textChanged,this,[this,token](const QString &s) {
                edited(token,s);
            });
            return field;
        }
        if (c.kind==SF_STATIC) {
            auto *label=new QLabel(this);
            label->setTextFormat(Qt::PlainText);
            label->setWordWrap(true);
            if (c.style&0x1000) label->setFrameStyle(QFrame::HLine|QFrame::Sunken);
            return label;
        }
        QAbstractButton *button;
        switch (c.style&15) {
        case 7: return new QGroupBox(this);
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
            if (ioctl(display_tty_fd,SF_DISPLAY_NOTIFY,&event)<0) retry=true;
        });
        return button;
    }
    void updateChildren(const Children &list) {
        int oldHeight=menuHeight;
        menuHeight=0;
        for (size_t i=0;i<list.size();i++) {
            const auto &c=list[i];
            auto *&widget=children[i];
            if (tokens[i]!=c.token || (widget && c.kind==SF_LISTVIEW && widget->property("view").toUInt()!=(c.style&3))) {
                delete widget;
                models[i].reset();
                widget=c.token?createChild(c):nullptr;
                if (widget) widget->setProperty("view",c.style&3);
                tokens[i]=c.token;
            }
            if (!widget) continue;
            QSignalBlocker block(widget);
            widget->setEnabled(!(c.style&0x08000000));
            if (c.kind==SF_LISTVIEW || c.kind==SF_MENU || c.kind==SF_TAB) updateModel(widget,c,i);
            else if (auto *group=qobject_cast<QGroupBox *>(widget)) group->setTitle(text(c));
            else if (auto *slider=qobject_cast<QSlider *>(widget)) {
                slider->setRange(c.minimum,c.maximum);
                slider->setValue(int(c.checked));
            }
            else if (auto *status=qobject_cast<QStatusBar *>(widget)) status->showMessage(text(c));
            else if (auto *button=qobject_cast<QAbstractButton *>(widget)) {
                button->setText(text(c));
                if (auto *check=qobject_cast<QCheckBox *>(button))
                    check->setCheckState(c.checked==2?Qt::PartiallyChecked:c.checked?Qt::Checked:Qt::Unchecked);
                else button->setChecked(c.checked);
            } else if (auto *edit=qobject_cast<KLineEdit *>(widget)) {
                edit->setMaxLength(c.maximum>0?qMin(c.maximum,SF_CONTROL_TEXT-1):SF_CONTROL_TEXT-1);
                if (edit->text()!=text(c)) edit->setText(text(c));
            } else if (auto *edit=qobject_cast<QPlainTextEdit *>(widget)) {
                if (edit->toPlainText()!=text(c)) edit->setPlainText(text(c));
            } else if (auto *label=qobject_cast<QLabel *>(widget)) {
                if ((c.style&31)==3) label->setPixmap(QIcon::fromTheme(QStringLiteral("application-x-executable")).pixmap(32));
                else label->setText(text(c));
            }
            if (c.kind==SF_MENU) {
                widget->ensurePolished();
                menuHeight=widget->sizeHint().height();
            }
        }
        for (size_t i=0;i<list.size();i++) {
            const auto &c=list[i];
            auto *widget=children[i];
            if (!widget) continue;
            if (c.kind==SF_MENU) widget->setGeometry(0,0,width(),menuHeight);
            else widget->setGeometry(c.x,c.y+menuHeight,c.w,c.h);
            widget->setVisible(c.style&0x10000000);
        }
        if (isVisible() && menuHeight!=oldHeight)
            send(info.id,5,0,(qMax(120-SF_TITLE_HEIGHT,height()-menuHeight)<<16)|width());
    }
};

QHash<uint32_t,QPointer<QWidget>> windows;
void openFile(const SfWindow &w,const SfControl &c) {
    auto *picker=new QFileDialog(windows.value(w.owner),QString::fromUtf8(w.title),QStringLiteral("/Windows/Apps"));
    windows.insert(w.id,picker);
    picker->setFileMode(QFileDialog::ExistingFile);
    picker->setWindowModality(w.owner?Qt::WindowModal:Qt::NonModal);
    QStringList filters;
    for (unsigned i=0;i<SF_CONTROL_TEXT && c.text[i];) {
        QString name=string(c.text+i);
        i+=name.size()+1;
        if (i>=SF_CONTROL_TEXT || !c.text[i]) break;
        QString patterns=string(c.text+i);
        i+=patterns.size()+1;
        name=name.section(QStringLiteral(" ("),0,0);
        filters<<name+QStringLiteral(" (")+patterns.replace(u';',u' ').replace(QStringLiteral("*.*"),QStringLiteral("*"))+u')';
    }
    if (!filters.isEmpty()) {
        picker->setNameFilters(filters);
        if (c.id && c.id<=filters.size()) picker->selectNameFilter(filters[c.id-1]);
    }
    QObject::connect(picker,&QDialog::finished,picker,[picker,w,token=c.token](int result) {
        SfNotification event{w.id,w.controls,{}};
        event.control.token=token; event.control.kind=SF_FILE;
        if (result==QDialog::Accepted && !picker->selectedFiles().isEmpty()) {
            QString path=QStringLiteral("Z:")+picker->selectedFiles().first();
            path.replace(u'/',u'\\');
            if (path.size()<SF_CONTROL_TEXT) {
                std::copy_n(path.utf16(),path.size(),event.control.text);
                event.control.checked=1;
            }
        }
        if (ioctl(display_tty_fd,SF_DISPLAY_NOTIFY,&event)<0) send(w.id,0x10);
    });
    picker->show();
}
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
    int n=ioctl(display_tty_fd,SF_DISPLAY_LIST,list);
    if (n<0) return;
    for (auto it=windows.begin();it!=windows.end();) {
        if (std::none_of(list,list+n,[&](const auto &w) { return w.id==it.key(); })) {
            delete it.value().data();
            it=windows.erase(it);
        } else ++it;
    }
    for (int i=0;i<n;i++) {
        const auto &w=list[i];
        auto *widget=windows.value(w.id).data();
        if (qobject_cast<QDialog *>(widget)) continue;
        auto *client=static_cast<Client *>(widget);
        Children controls{};
        bool changed=w.controls && (!client || client->info.controls!=w.controls);
        if (changed) {
            SfChildren request{w.id,w.controls,uintptr_t(controls.data())};
            if (ioctl(display_tty_fd,SF_DISPLAY_CHILDREN,&request)<0) { retry=true; continue; }
            if (controls[0].kind==SF_DIALOG) { dialog(w,controls[0]); continue; }
            if (controls[0].kind==SF_FILE) { openFile(w,controls[0]); continue; }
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
            if (surface.isNull() || ioctl(display_tty_fd,SF_DISPLAY_SURFACE,&request)<0) { retry=true; continue; }
            client->pixels=surface;
        }
        client->info=w;
        client->setWindowTitle(QString::fromUtf8(w.title));
        if (changed) client->updateChildren(controls);
        if (!widget) client->show();
        client->update();
    }
}

void run_display() {
    int argc=1;
    char name[]="sf-win32";
    char *argv[]={name,nullptr};
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    QTimer frame;
    QObject::connect(&frame,&QTimer::timeout,&app,[] {
        if (retry) { retry=false; sync_windows(); }
        if (!display_frame()) QCoreApplication::exit();
    });
    frame.start(20);
    app.exec();
    frame.stop();
    for (auto id:windows.keys()) send(id,0x10);
    SfWindow list[SF_WIN_COUNT];
    for (int i=0;i<50 && ioctl(display_tty_fd,SF_DISPLAY_LIST,list)>0;i++) usleep(20000);
    for (auto &w:windows) delete w.data();
    windows.clear();
}
