// SM-G532F minimal server panel — Qt5 Widgets + linuxfb + evdev touch
#include <QApplication>
#include <QWidget>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QProgressBar>
#include <QTimer>
#include <QProcess>
#include <QFile>
#include <QDir>
#include <QRegularExpression>
#include <QDateTime>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QSlider>
#include <QButtonGroup>
#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTouchEvent>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QByteArray>
#include <QDebug>
#include <qtermwidget.h>
#include <functional>

static QString readFile(const QString &p) {
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(f.readAll());
}

static bool writeText(const QString &p, const QString &s) {
    QFile f(p);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(s.toUtf8()) == s.toUtf8().size();
}

static QString runCmd(const QString &cmd, int timeout = 4000) {
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start("/bin/sh", QStringList() << "-c" << cmd);
    if (!p.waitForFinished(timeout)) {
        p.kill();
        p.waitForFinished(500);
    }
    return QString::fromUtf8(p.readAll());
}

static QString trimNum(const QString &s) {
    return s.trimmed();
}

static bool isInstalled(const QString &path) {
    return QFile::exists(path);
}

static QList<int> pidsOf(const QString &comm) {
    QList<int> out;
    QDir d("/proc");
    const QStringList entries = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &e : entries) {
        bool ok = false;
        e.toInt(&ok);
        if (!ok) continue;
        if (readFile("/proc/" + e + "/comm").trimmed() == comm) out << e.toInt();
    }
    return out;
}

static QString ifaceIp(const QString &iface) {
    QString s = runCmd("ip -4 addr show " + iface, 1200);
    QRegularExpression re("inet\\s+([0-9.]+/[0-9]+)");
    QRegularExpressionMatch m = re.match(s);
    return m.hasMatch() ? m.captured(1) : QString();
}

static int batteryCapacity() {
    return readFile("/sys/class/power_supply/battery/capacity").trimmed().toInt();
}

static double cpuTemp() {
    for (int i = 0; i < 7; ++i) {
        QString p = QString("/sys/class/thermal/thermal_zone%1/temp").arg(i);
        int v = readFile(p).trimmed().toInt();
        if (v > 0) return v / 1000.0;
    }
    return 0.0;
}

static QString batteryStatusText(const QString &s) {
    if (s == "Charging") return "Charging";
    if (s == "Discharging") return "Discharging";
    if (s == "Full") return "Full";
    if (s == "Not charging") return "Not charging";
    if (s == "Unknown") return "Unknown";
    return s;
}

static QString uptimeText() {
    double sec = readFile("/proc/uptime").section(' ', 0, 0).toDouble();
    int d = int(sec / 86400); sec -= d * 86400;
    int h = int(sec / 3600); sec -= h * 3600;
    int m = int(sec / 60);
    if (d > 0) return QString("%1d %2h %3m").arg(d).arg(h).arg(m);
    if (h > 0) return QString("%1h %2m").arg(h).arg(m);
    return QString("%1m").arg(m);
}

class MainWindow : public QWidget {
public:
    explicit MainWindow(QWidget *parent = nullptr) : QWidget(parent) {
        setWindowFlags(Qt::FramelessWindowHint);
        setFixedSize(540, 960);
        setObjectName("root");
        buildUi();
        applyStyle();

        idleTimer = new QTimer(this);
        idleTimer->setSingleShot(true);
        connect(idleTimer, &QTimer::timeout, this, [this]() { setBrightness(0); });
        idleTimer->start(180000);
        qApp->installEventFilter(this);

        QTimer *tick = new QTimer(this);
        connect(tick, &QTimer::timeout, this, [this]() { updateStats(); });
        tick->start(1000);
        QTimer *slow = new QTimer(this);
        connect(slow, &QTimer::timeout, this, [this]() { updateServices(); updateNetwork(); });
        slow->start(2500);

        setBrightness(200);
        updateStats();
        updateServices();
        updateNetwork();
        updateStorage();
    }

    void setPage(int index) {
        if (stack && index >= 0 && index < stack->count()) stack->setCurrentIndex(index);
    }

    void showKeyboard(bool on) {
        if (keyboard) keyboard->setVisible(on);
    }

    void runInTerminal(const QString &cmd) {
        if (term) term->sendText(cmd + "\n");
    }

    void screenshotAfter(int ms, const QString &path) {
        QTimer::singleShot(ms, this, [this, path]() {
            grab().save(path);
            qApp->quit();
        });
    }

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override {
        Q_UNUSED(obj);
        if (qEnvironmentVariableIsSet("PANEL_DEBUG")) {
            if (ev->type() == QEvent::TouchBegin) {
                QTouchEvent *te = static_cast<QTouchEvent *>(ev);
                if (!te->touchPoints().isEmpty())
                    qDebug() << "TOUCH" << te->touchPoints().first().pos();
            } else if (ev->type() == QEvent::MouseButtonPress) {
                QMouseEvent *me = static_cast<QMouseEvent *>(ev);
                qDebug() << "MOUSE" << me->pos();
            }
        }
        if (ev->type() == QEvent::MouseButtonPress || ev->type() == QEvent::TouchBegin ||
            ev->type() == QEvent::KeyPress) {
            bool wasOff = screenOff;
            wakeScreen();
            idleTimer->start(180000);
            if (wasOff) return true;  // ilk dokunus sadece ekrani acsin
        }
        return false;
    }

private:
    QStackedWidget *stack = nullptr;
    QLabel *timeLbl = nullptr, *batTop = nullptr, *tempTop = nullptr, *ipTop = nullptr;

    QLabel *cpuVal = nullptr, *cpuSub = nullptr;
    QLabel *ramVal = nullptr, *ramSub = nullptr;
    QProgressBar *ramBar = nullptr;
    QLabel *tempVal = nullptr, *tempSub = nullptr;
    QLabel *batVal = nullptr, *batSub = nullptr;
    QLabel *upVal = nullptr, *upSub = nullptr;
    QLabel *netVal = nullptr, *netSub = nullptr;
    QLabel *sysVal = nullptr, *sysSub = nullptr;

    QList<QPair<QString, QLabel *>> serviceRows;

    QLabel *netIp = nullptr, *netMac = nullptr, *netGw = nullptr, *netDns = nullptr, *netSig = nullptr;
    QPlainTextEdit *netDetail = nullptr;

    QVBoxLayout *storageList = nullptr;

    QLabel *pwrCap = nullptr, *pwrStatus = nullptr, *pwrVolt = nullptr, *pwrCur = nullptr, *pwrTemp = nullptr;
    QLabel *guardLbl = nullptr;
    QSlider *brightness = nullptr;

    QTermWidget *term = nullptr;
    QWidget *keyboard = nullptr;

    QTimer *idleTimer = nullptr;
    bool screenOff = false;
    int lastBrightness = 200;

    long long lastCpuTotal = 0, lastCpuIdle = 0;
    qint64 lastInteraction = 0;
    bool rebootArmed = false, shutdownArmed = false;

    QLabel *makeTitle(const QString &t) {
        QLabel *l = new QLabel(t);
        l->setObjectName("pageTitle");
        return l;
    }

    QFrame *makeCard(const QString &title, QLabel **value, QLabel **sub) {
        QFrame *f = new QFrame;
        f->setObjectName("card");
        QVBoxLayout *v = new QVBoxLayout(f);
        v->setContentsMargins(12, 10, 12, 10);
        v->setSpacing(4);
        QLabel *t = new QLabel(title);
        t->setObjectName("cardTitle");
        QLabel *val = new QLabel("--");
        val->setObjectName("cardValue");
        QLabel *sb = new QLabel("");
        sb->setObjectName("cardSub");
        v->addWidget(t);
        v->addWidget(val);
        v->addWidget(sb);
        v->addStretch(1);
        if (value) *value = val;
        if (sub) *sub = sb;
        return f;
    }

    QPushButton *button(const QString &text, const QString &obj = QString()) {
        QPushButton *b = new QPushButton(text);
        if (!obj.isEmpty()) b->setObjectName(obj);
        b->setMinimumHeight(46);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    }

    QWidget *buildDashboard() {
        QWidget *p = new QWidget;
        QVBoxLayout *v = new QVBoxLayout(p);
        v->setContentsMargins(12, 8, 12, 8);
        v->setSpacing(8);
        v->addWidget(makeTitle("Server Status"));

        QGridLayout *g = new QGridLayout;
        g->setSpacing(8);
        g->addWidget(makeCard("CPU", &cpuVal, &cpuSub), 0, 0);
        g->addWidget(makeCard("RAM", &ramVal, &ramSub), 0, 1);
        g->addWidget(makeCard("Temperature", &tempVal, &tempSub), 1, 0);
        g->addWidget(makeCard("Battery", &batVal, &batSub), 1, 1);
        g->addWidget(makeCard("Uptime", &upVal, &upSub), 2, 0);
        g->addWidget(makeCard("Network", &netVal, &netSub), 2, 1);
        QFrame *sys = makeCard("System", &sysVal, &sysSub);
        g->addWidget(sys, 3, 0, 1, 2);
        sysVal->setText("mt6737 · Linux 3.18.19");
        sysVal->setStyleSheet("font-size:18px;");
        sysSub->setText("eMMC rootfs · SSH :22");
        v->addLayout(g);

        ramBar = new QProgressBar;
        ramBar->setRange(0, 100);
        ramBar->setTextVisible(false);
        ramBar->setFixedHeight(8);
        v->addWidget(ramBar);
        v->addStretch(1);
        return p;
    }

    QWidget *buildServices() {
        QWidget *p = new QWidget;
        QVBoxLayout *v = new QVBoxLayout(p);
        v->setContentsMargins(12, 8, 12, 8);
        v->setSpacing(6);
        v->addWidget(makeTitle("Services"));

        addService(v, "SSH (dropbear)", "dropbear",
                   []() { runCmd("rm -f /run/no_ssh"); },
                   []() { runCmd("touch /run/no_ssh; killall dropbear 2>/dev/null"); },
                   []() { runCmd("touch /run/no_ssh; killall dropbear 2>/dev/null; sleep 1; rm -f /run/no_ssh"); },
                   true);

        addService(v, "WiFi (wpa_supplicant)", "wpa_supplicant",
                   []() { runCmd("/usr/local/bin/net-reconnect >/dev/null 2>&1 &"); },
                   []() { runCmd("killall wpa_supplicant 2>/dev/null; ip addr flush dev wlan0 2>/dev/null"); },
                   []() { runCmd("/usr/local/bin/net-reconnect >/dev/null 2>&1 &"); },
                   true);

        addService(v, "Panel", "panel",
                   []() { runCmd("rm -f /run/no_panel"); },
                   []() { runCmd("touch /run/no_panel; killall panel 2>/dev/null"); },
                   []() { runCmd("touch /run/no_panel; killall panel 2>/dev/null; sleep 1; rm -f /run/no_panel"); },
                   true, false);

        addService(v, "File Web UI", "filebrowser",
                   []() { runCmd("rm -f /run/no_filebrowser; pidof filebrowser >/dev/null || (/usr/local/bin/filebrowser-run >>/var/log/filebrowser.log 2>&1 &)"); },
                   []() { runCmd("touch /run/no_filebrowser; killall filebrowser 2>/dev/null"); },
                   []() { runCmd("touch /run/no_filebrowser; killall filebrowser 2>/dev/null; sleep 1; rm -f /run/no_filebrowser; (/usr/local/bin/filebrowser-run >>/var/log/filebrowser.log 2>&1 &)"); },
                   isInstalled("/usr/local/bin/filebrowser"));

        addService(v, "Web (lighttpd)", "lighttpd",
                   []() { runCmd("lighttpd -f /etc/lighttpd/lighttpd.conf 2>/dev/null"); },
                   []() { runCmd("killall lighttpd 2>/dev/null"); },
                   []() { runCmd("killall lighttpd 2>/dev/null; sleep 1; lighttpd -f /etc/lighttpd/lighttpd.conf 2>/dev/null"); },
                   isInstalled("/usr/sbin/lighttpd"));

        addService(v, "MQTT (mosquitto)", "mosquitto",
                   []() { runCmd("mosquitto -d 2>/dev/null"); },
                   []() { runCmd("killall mosquitto 2>/dev/null"); },
                   []() { runCmd("killall mosquitto 2>/dev/null; sleep 1; mosquitto -d 2>/dev/null"); },
                   isInstalled("/usr/sbin/mosquitto"));

        addService(v, "Cron", "crond",
                   []() { runCmd("crond -b -l 8 2>/dev/null"); },
                   []() { runCmd("killall crond 2>/dev/null"); },
                   []() { runCmd("killall crond 2>/dev/null; sleep 1; crond -b -l 8 2>/dev/null"); },
                   isInstalled("/usr/sbin/crond"));

        v->addStretch(1);
        return p;
    }

    void addService(QVBoxLayout *v, const QString &name, const QString &comm,
                    std::function<void()> start, std::function<void()> stop,
                    std::function<void()> restart, bool installed, bool allowStop = true) {
        QFrame *f = new QFrame;
        f->setObjectName("card");
        QHBoxLayout *h = new QHBoxLayout(f);
        h->setContentsMargins(10, 6, 10, 6);
        h->setSpacing(6);

        QVBoxLayout *names = new QVBoxLayout;
        names->setSpacing(1);
        QLabel *n = new QLabel(name);
        n->setObjectName("svcName");
        QLabel *st = new QLabel(installed ? "checking" : "not installed");
        st->setObjectName("svcStatus");
        st->setProperty("installed", installed);
        names->addWidget(n);
        names->addWidget(st);
        h->addLayout(names, 1);

        QPushButton *bStart = button("Start");
        QPushButton *bStop = button("Stop");
        QPushButton *bRestart = button("Restart");
        bStart->setFixedWidth(76);
        bStop->setFixedWidth(76);
        bRestart->setFixedWidth(76);
        if (!installed) {
            bStart->setEnabled(false);
            bStop->setEnabled(false);
            bRestart->setEnabled(false);
            st->setText("not installed");
        } else {
            connect(bStart, &QPushButton::clicked, this, [this, start]() { start(); updateServices(); });
            if (allowStop) {
                connect(bStop, &QPushButton::clicked, this, [this, stop]() { stop(); updateServices(); });
            } else {
                bStop->setEnabled(false);
                bStop->setText("—");
            }
            connect(bRestart, &QPushButton::clicked, this, [this, restart]() { restart(); updateServices(); });
        }
        h->addWidget(bStart);
        h->addWidget(bStop);
        h->addWidget(bRestart);
        v->addWidget(f);
        serviceRows.append(qMakePair(comm, st));
    }

    QWidget *buildNetwork() {
        QWidget *p = new QWidget;
        QVBoxLayout *v = new QVBoxLayout(p);
        v->setContentsMargins(12, 8, 12, 8);
        v->setSpacing(8);
        v->addWidget(makeTitle("Network"));

        QFrame *card = new QFrame;
        card->setObjectName("card");
        QVBoxLayout *cv = new QVBoxLayout(card);
        cv->setContentsMargins(12, 8, 12, 8);
        cv->setSpacing(4);
        netIp = new QLabel("IP: --");
        netMac = new QLabel("MAC: --");
        netGw = new QLabel("Gateway: --");
        netDns = new QLabel("DNS: --");
        netSig = new QLabel("Signal: --");
        cv->addWidget(netIp);
        cv->addWidget(netMac);
        cv->addWidget(netGw);
        cv->addWidget(netDns);
        cv->addWidget(netSig);
        v->addWidget(card);

        QHBoxLayout *h = new QHBoxLayout;
        QPushButton *re = button("Reconnect", "accent");
        QPushButton *ping = button("Ping 1.1.1.1");
        QPushButton *detail = button("Details");
        h->addWidget(re);
        h->addWidget(ping);
        h->addWidget(detail);
        v->addLayout(h);

        netDetail = new QPlainTextEdit;
        netDetail->setReadOnly(true);
        netDetail->setMaximumBlockCount(300);
        netDetail->setFont(QFont("DejaVu Sans Mono", 9));
        v->addWidget(netDetail, 1);

        connect(re, &QPushButton::clicked, this, [this]() {
            netDetail->setPlainText("Reconnecting WiFi...");
            QCoreApplication::processEvents();
            netDetail->setPlainText(runCmd("/usr/local/bin/net-reconnect 2>&1", 12000));
            updateNetwork();
        });
        connect(ping, &QPushButton::clicked, this, [this]() {
            netDetail->setPlainText("Ping test...");
            QCoreApplication::processEvents();
            netDetail->setPlainText(runCmd("ping -c 3 -W 2 1.1.1.1 2>&1", 9000));
        });
        connect(detail, &QPushButton::clicked, this, [this]() {
            netDetail->setPlainText(runCmd("ip addr; echo; ip route; echo; cat /etc/resolv.conf", 2500));
        });
        return p;
    }

    QWidget *buildStorage() {
        QWidget *p = new QWidget;
        QVBoxLayout *v = new QVBoxLayout(p);
        v->setContentsMargins(12, 8, 12, 8);
        v->setSpacing(8);
        v->addWidget(makeTitle("Storage"));
        storageList = new QVBoxLayout;
        storageList->setSpacing(6);
        v->addLayout(storageList);
        QHBoxLayout *h = new QHBoxLayout;
        QPushButton *mountSd = button("Mount SD", "accent");
        QPushButton *refresh = button("Refresh");
        h->addWidget(mountSd);
        h->addWidget(refresh);
        v->addLayout(h);
        v->addStretch(1);
        connect(mountSd, &QPushButton::clicked, this, [this]() {
            runCmd("mkdir -p /mnt/sd; grep -q ' /mnt/sd ' /proc/mounts || mount -t vfat -o rw /dev/mmcblk1p1 /mnt/sd 2>/dev/null", 4000);
            updateStorage();
        });
        connect(refresh, &QPushButton::clicked, this, [this]() { updateStorage(); });
        return p;
    }

    QWidget *buildPower() {
        QWidget *p = new QWidget;
        QVBoxLayout *v = new QVBoxLayout(p);
        v->setContentsMargins(12, 8, 12, 8);
        v->setSpacing(8);
        v->addWidget(makeTitle("Power & Battery"));

        QFrame *card = new QFrame;
        card->setObjectName("card");
        QVBoxLayout *cv = new QVBoxLayout(card);
        cv->setContentsMargins(12, 8, 12, 8);
        cv->setSpacing(3);
        pwrCap = new QLabel("Battery: --");
        pwrStatus = new QLabel("Status: --");
        pwrVolt = new QLabel("Voltage: --");
        pwrCur = new QLabel("Current: --");
        pwrTemp = new QLabel("Battery temp: --");
        guardLbl = new QLabel("Battery protection: --");
        cv->addWidget(pwrCap);
        cv->addWidget(pwrStatus);
        cv->addWidget(pwrVolt);
        cv->addWidget(pwrCur);
        cv->addWidget(pwrTemp);
        cv->addWidget(guardLbl);
        v->addWidget(card);

        QPushButton *guardBtn = button("Toggle Protection");
        connect(guardBtn, &QPushButton::clicked, this, [this]() {
            if (QFile::exists("/run/battery-guard.off"))
                QFile::remove("/run/battery-guard.off");
            else
                writeText("/run/battery-guard.off", "1");
            updateGuard();
        });
        v->addWidget(guardBtn);

        QLabel *bl = new QLabel("Screen brightness");
        brightness = new QSlider(Qt::Horizontal);
        brightness->setRange(10, 255);
        brightness->setValue(200);
        connect(brightness, &QSlider::valueChanged, this, [this](int v) {
            lastBrightness = v;
            setBrightness(v);
        });
        v->addWidget(bl);
        v->addWidget(brightness);

        QPushButton *off = button("Screen Off");
        QPushButton *reboot = button("Reboot", "danger");
        QPushButton *shutdown = button("Power Off", "danger");
        v->addWidget(off);
        v->addWidget(reboot);
        v->addWidget(shutdown);
        v->addStretch(1);

        connect(off, &QPushButton::clicked, this, [this]() { setBrightness(0); });
        connect(reboot, &QPushButton::clicked, this, [this, reboot]() {
            if (!rebootArmed) {
                rebootArmed = true;
                reboot->setText("Are you sure? Tap again");
                QTimer::singleShot(3000, this, [this, reboot]() {
                    rebootArmed = false;
                    reboot->setText("Reboot");
                });
            } else {
                QProcess::startDetached("/bin/sh", QStringList() << "-c" << "sync; reboot");
            }
        });
        connect(shutdown, &QPushButton::clicked, this, [this, shutdown]() {
            if (!shutdownArmed) {
                shutdownArmed = true;
                shutdown->setText("Are you sure? Tap again");
                QTimer::singleShot(3000, this, [this, shutdown]() {
                    shutdownArmed = false;
                    shutdown->setText("Power Off");
                });
            } else {
                QProcess::startDetached("/bin/sh", QStringList() << "-c" << "sync; poweroff");
            }
        });
        return p;
    }

    QWidget *buildTerminal() {
        QWidget *p = new QWidget;
        QVBoxLayout *v = new QVBoxLayout(p);
        v->setContentsMargins(12, 8, 12, 8);
        v->setSpacing(6);
        v->addWidget(makeTitle("Terminal"));

        term = new QTermWidget(0, p);
        term->setShellProgram("/bin/bash");
        term->setArgs(QStringList() << "-l");
        term->setWorkingDirectory("/root");
        term->setColorScheme("WhiteOnBlack");
        term->setFont(QFont("DejaVu Sans Mono", 10));
        term->setHistorySize(3000);
        term->setScrollBarPosition(QTermWidgetInterface::ScrollBarRight);
        term->setTerminalSizeHint(false);
        term->setFlowControlEnabled(false);
        term->setEnvironment(QStringList() << "TERM=xterm-256color" << "LANG=C.UTF-8");
        term->startShellProgram();
        v->addWidget(term, 1);

        QHBoxLayout *tools = new QHBoxLayout;
        QPushButton *kbd = button("Keyboard");
        QPushButton *ctrlc = button("Ctrl+C");
        QPushButton *pgup = button("Page ↑");
        QPushButton *pgdn = button("Page ↓");
        tools->addWidget(kbd);
        tools->addWidget(ctrlc);
        tools->addWidget(pgup);
        tools->addWidget(pgdn);
        v->addLayout(tools);

        QHBoxLayout *quick = new QHBoxLayout;
        const QStringList qs = {"uptime", "free -m", "df -h", "ip a", "apk info"};
        for (const QString &q : qs) {
            QPushButton *b = button(q);
            b->setMinimumHeight(38);
            connect(b, &QPushButton::clicked, this, [this, q]() {
                if (term) term->sendText(q + "\n");
            });
            quick->addWidget(b);
        }
        v->addLayout(quick);

        keyboard = buildKeyboard();
        keyboard->setVisible(false);
        v->addWidget(keyboard);

        connect(kbd, &QPushButton::clicked, this, [this]() {
            keyboard->setVisible(!keyboard->isVisible());
        });
        connect(ctrlc, &QPushButton::clicked, this, [this]() {
            if (term) term->sendText(QString(QChar(3)));
        });
        connect(pgup, &QPushButton::clicked, this, [this]() {
            if (term) term->sendText("\033[5~");
        });
        connect(pgdn, &QPushButton::clicked, this, [this]() {
            if (term) term->sendText("\033[6~");
        });
        return p;
    }

    QWidget *buildKeyboard() {
        QWidget *w = new QWidget;
        QGridLayout *g = new QGridLayout(w);
        g->setContentsMargins(0, 0, 0, 0);
        g->setSpacing(3);
        const QStringList rows = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm./", "_:|><&;=+"};
        for (int r = 0; r < rows.size(); ++r) {
            for (int c = 0; c < rows[r].size(); ++c) {
                QString ch = QString(rows[r][c]);
                QPushButton *b = new QPushButton(ch);
                b->setFocusPolicy(Qt::NoFocus);
                b->setMinimumHeight(42);
                b->setMinimumWidth(40);
                connect(b, &QPushButton::clicked, this, [this, ch]() {
                    if (term) term->sendText(ch);
                });
                g->addWidget(b, r, c);
            }
        }
        QPushButton *space = new QPushButton("Space");
        space->setFocusPolicy(Qt::NoFocus);
        space->setMinimumHeight(42);
        connect(space, &QPushButton::clicked, this, [this]() { if (term) term->sendText(" "); });
        g->addWidget(space, 5, 0, 1, 4);

        QPushButton *bs = new QPushButton("Backspace");
        bs->setFocusPolicy(Qt::NoFocus);
        bs->setMinimumHeight(42);
        connect(bs, &QPushButton::clicked, this, [this]() {
            if (term) {
                QKeyEvent ev(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
                term->sendKeyEvent(&ev);
            }
        });
        g->addWidget(bs, 5, 4, 1, 2);

        QPushButton *enter = new QPushButton("Enter");
        enter->setFocusPolicy(Qt::NoFocus);
        enter->setMinimumHeight(42);
        enter->setObjectName("accent");
        connect(enter, &QPushButton::clicked, this, [this]() {
            if (term) {
                QKeyEvent ev(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                term->sendKeyEvent(&ev);
            }
        });
        g->addWidget(enter, 5, 6, 1, 2);

        QPushButton *hide = new QPushButton("Close");
        hide->setFocusPolicy(Qt::NoFocus);
        hide->setMinimumHeight(42);
        connect(hide, &QPushButton::clicked, this, [this]() { keyboard->setVisible(false); });
        g->addWidget(hide, 5, 8, 1, 2);
        return w;
    }


    void applyStyle() {
        setStyleSheet(R"(
            QWidget#root { background: #0e1116; color: #e8eef7; font-family: "DejaVu Sans"; font-size: 15px; }
            QLabel { background: transparent; color: #e8eef7; }
            QLabel#pageTitle { font-size: 21px; font-weight: bold; color: #f2f6fb; }
            QFrame#topbar { background: #131820; border-bottom: 1px solid #232b36; }
            QFrame#nav { background: #131820; border-top: 1px solid #232b36; }
            QPushButton:checked { background: #2f6fbf; border-color: #4b8fe0; }
            QFrame#card { background: #171c23; border: 1px solid #28303b; border-radius: 10px; }
            QLabel#cardTitle { font-size: 13px; color: #8fa3ba; }
            QLabel#cardValue { font-size: 23px; font-weight: bold; color: #eaf2ff; }
            QLabel#cardSub { font-size: 12px; color: #8fa3ba; }
            QLabel#svcName { font-size: 15px; font-weight: bold; }
            QLabel#svcStatus { font-size: 12px; color: #8fa3ba; }
            QPushButton { background: #222a35; color: #e8eef7; border: 1px solid #364150; border-radius: 8px; padding: 6px 8px; font-size: 14px; }
            QPushButton:pressed { background: #2f6fbf; }
            QPushButton:disabled { color: #5d6b7c; background: #181d24; border-color: #252c35; }
            QPushButton#accent { background: #2f6fbf; border-color: #4b8fe0; font-weight: bold; }
            QPushButton#danger { background: #7f2d2d; border-color: #a34747; }
            QLineEdit, QPlainTextEdit { background: #090c10; color: #dfe8f3; border: 1px solid #28303b; border-radius: 6px; padding: 5px; }
            QProgressBar { background: #0b0e12; border: 1px solid #28303b; border-radius: 4px; }
            QProgressBar::chunk { background: #2f6fbf; border-radius: 3px; }
            QSlider::groove:horizontal { height: 8px; background: #222a35; border-radius: 4px; }
            QSlider::handle:horizontal { width: 28px; margin: -10px 0; background: #4b8fe0; border-radius: 14px; }
        )");
    }

    QWidget *navButton(const QString &text, int index, QButtonGroup *group) {
        QPushButton *b = new QPushButton(text);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumHeight(56);
        b->setFont(QFont("DejaVu Sans", 11));
        group->addButton(b, index);
        connect(b, &QPushButton::clicked, this, [this, index]() {
            stack->setCurrentIndex(index);
            if (index == 2) updateNetwork();
            if (index == 3) updateStorage();
            if (index == 4) updatePower();
        });
        return b;
    }

    void buildUi() {
        QVBoxLayout *root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        QFrame *top = new QFrame;
        top->setObjectName("topbar");
        QHBoxLayout *th = new QHBoxLayout(top);
        th->setContentsMargins(12, 6, 12, 6);
        th->setSpacing(8);
        timeLbl = new QLabel("--:--");
        timeLbl->setFont(QFont("DejaVu Sans", 19, QFont::Bold));
        batTop = new QLabel("--%");
        tempTop = new QLabel("--°C");
        ipTop = new QLabel("--");
        ipTop->setStyleSheet("color:#8fa3ba;");
        th->addWidget(timeLbl);
        th->addStretch(1);
        th->addWidget(tempTop);
        th->addWidget(batTop);
        th->addWidget(ipTop);
        root->addWidget(top);

        stack = new QStackedWidget;
        stack->addWidget(buildDashboard());
        stack->addWidget(buildServices());
        stack->addWidget(buildNetwork());
        stack->addWidget(buildStorage());
        stack->addWidget(buildPower());
        stack->addWidget(buildTerminal());
        root->addWidget(stack, 1);

        QFrame *nav = new QFrame;
        nav->setObjectName("nav");
        QHBoxLayout *nh = new QHBoxLayout(nav);
        nh->setContentsMargins(4, 4, 4, 4);
        nh->setSpacing(4);
        QButtonGroup *group = new QButtonGroup(this);
        group->setExclusive(true);
        const QStringList names = {"Status", "Services", "Network", "Disk", "Power", "Terminal"};
        for (int i = 0; i < names.size(); ++i) nh->addWidget(navButton(names[i], i, group));
        root->addWidget(nav);
        group->button(0)->setChecked(true);
    }

    void updateStats() {
        QDateTime now = QDateTime::currentDateTime();
        timeLbl->setText(now.toString("HH:mm"));

        // CPU
        QString stat = readFile("/proc/stat");
        QString first = stat.section('\n', 0, 0);
        QStringList f = first.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (f.size() >= 5) {
            long long total = 0;
            for (int i = 1; i < f.size(); ++i) total += f[i].toLongLong();
            long long idle = f[4].toLongLong() + (f.size() > 5 ? f[5].toLongLong() : 0);
            long long dt = total - lastCpuTotal;
            long long di = idle - lastCpuIdle;
            int pct = dt > 0 ? int(100 * (dt - di) / dt) : 0;
            lastCpuTotal = total;
            lastCpuIdle = idle;
            cpuVal->setText(QString("%1%").arg(pct));
            cpuSub->setText("4 cores · 1.4 GHz");
        }

        // RAM
        QString mem = readFile("/proc/meminfo");
        auto kb = [&mem](const QString &key) -> long long {
            QRegularExpression re(key + ":\\s+(\\d+)");
            auto m = re.match(mem);
            return m.hasMatch() ? m.captured(1).toLongLong() : 0;
        };
        long long mt = kb("MemTotal"), mf = kb("MemAvailable");
        if (mf == 0) mf = kb("MemFree") + kb("Buffers") + kb("Cached");
        if (mt > 0) {
            long long used = (mt - mf) / 1024;
            ramVal->setText(QString("%1 / %2 MB").arg(used).arg(mt / 1024));
            ramSub->setText(QString("free %1 MB").arg(mf / 1024));
            ramBar->setValue(int(100 * (mt - mf) / mt));
        }

        // temp
        double t = cpuTemp();
        tempVal->setText(QString("%1 °C").arg(t, 0, 'f', 1));
        tempSub->setText("mtktscpu");
        tempTop->setText(QString("%1°C").arg(t, 0, 'f', 0));

        // battery
        int cap = batteryCapacity();
        QString status = readFile("/sys/class/power_supply/battery/status").trimmed();
        long long uv = readFile("/sys/class/power_supply/battery/voltage_now").trimmed().toLongLong();
        long long cur = readFile("/sys/class/power_supply/battery/current_now").trimmed().toLongLong();
        int btemp = readFile("/sys/class/power_supply/battery/temp").trimmed().toInt();
        batVal->setText(QString("%1%").arg(cap));
        batSub->setText(batteryStatusText(status));
        batTop->setText(QString("%1%").arg(cap));

        // uptime / load
        upVal->setText(uptimeText());
        QString load = readFile("/proc/loadavg").trimmed();
        upSub->setText("load: " + load.section(' ', 0, 2));

        // network
        QString ip = ifaceIp("wlan0");
        if (ip.isEmpty()) {
            netVal->setText("not connected");
            netSub->setText("wlan0");
            ipTop->setText("no network");
        } else {
            netVal->setText(ip.section('/', 0, 0));
            netSub->setText("wlan0 · SSH :22");
            ipTop->setText(ip.section('/', 0, 0));
        }

        updateGuard();

        // power labels
        if (pwrCap) {
            pwrCap->setText(QString("Battery: %1%").arg(cap));
            pwrStatus->setText("Status: " + batteryStatusText(status));
            pwrVolt->setText(QString("Voltage: %1 V").arg(uv / 1e6, 0, 'f', 2));
            pwrCur->setText(QString("Current: %1 mA").arg(cur < 0 ? -cur : cur));
            pwrTemp->setText(QString("Battery temp: %1 °C").arg(btemp / 10.0, 0, 'f', 1));
        }
    }

    void updateServices() {
        for (const auto &row : serviceRows) {
            const QString &comm = row.first;
            QLabel *lbl = row.second;
            if (!lbl->property("installed").toBool()) continue;
            bool up = !pidsOf(comm).isEmpty();
            lbl->setText(up ? "● running" : "○ stopped");
            lbl->setStyleSheet(up ? "color:#5ddc8a;" : "color:#8fa3ba;");
        }
    }

    void updateNetwork() {
        if (!netIp) return;
        QString ip = ifaceIp("wlan0");
        netIp->setText("IP: " + (ip.isEmpty() ? QString("none") : ip.section('/', 0, 0)));
        netMac->setText("MAC: " + readFile("/sys/class/net/wlan0/address").trimmed());
        QString route = runCmd("ip route 2>/dev/null | grep '^default' | head -n 1", 1200).trimmed();
        QString gw = route.section("via ", 1, 1).section(' ', 0, 0);
        netGw->setText("Gateway: " + (gw.isEmpty() ? QString("--") : gw));
        QString dns;
        for (const QString &line : readFile("/etc/resolv.conf").split('\n'))
            if (line.startsWith("nameserver")) dns += line.section(' ', 1, 1) + " ";
        netDns->setText("DNS: " + (dns.isEmpty() ? QString("--") : dns.trimmed()));
        QString wl = readFile("/proc/net/wireless");
        QString sig = "--";
        for (const QString &line : wl.split('\n')) {
            if (line.trimmed().startsWith("wlan0:")) {
                QStringList p = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
                if (p.size() > 3) {
                    QString qual = p[2];
                    QString level = p[3];
                    if (qual.endsWith('.')) qual.chop(1);
                    if (level.endsWith('.')) level.chop(1);
                    sig = "level " + level + " · " + "link " + qual;
                }
            }
        }
        netSig->setText("Signal: " + sig);
    }

    void updateGuard() {
        if (!guardLbl) return;
        int stop = 80, resume = 75;
        for (const QString &line : readFile("/etc/battery-guard.conf").split('\n')) {
            if (line.startsWith("STOP=")) stop = line.section('=', 1, 1).toInt();
            if (line.startsWith("RESUME=")) resume = line.section('=', 1, 1).toInt();
        }
        int slate = readFile("/sys/class/power_supply/battery/batt_slate_mode").trimmed().toInt();
        bool off = QFile::exists("/run/battery-guard.off");
        QString state = off ? QString("disabled") : (slate ? QString("charging stopped") : QString("charging enabled"));
        guardLbl->setText(QString("Battery protection: %1% → %2% · %3").arg(stop).arg(resume).arg(state));
    }

    void updatePower() {
        int cap = batteryCapacity();
        if (!pwrCap) return;
        pwrCap->setText(QString("Battery: %1%").arg(cap));
        pwrStatus->setText("Status: " + batteryStatusText(readFile("/sys/class/power_supply/battery/status").trimmed()));
        long long uv = readFile("/sys/class/power_supply/battery/voltage_now").trimmed().toLongLong();
        long long cur = readFile("/sys/class/power_supply/battery/current_now").trimmed().toLongLong();
        int btemp = readFile("/sys/class/power_supply/battery/temp").trimmed().toInt();
        pwrVolt->setText(QString("Voltage: %1 V").arg(uv / 1e6, 0, 'f', 2));
        pwrCur->setText(QString("Current: %1 mA").arg(cur < 0 ? -cur : cur));
        pwrTemp->setText(QString("Battery temp: %1 °C").arg(btemp / 10.0, 0, 'f', 1));
    }

    void updateStorage() {
        if (!storageList) return;
        while (QLayoutItem *it = storageList->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        QString out = runCmd("df -kP 2>/dev/null", 2500);
        for (const QString &line : out.split('\n')) {
            if (!line.startsWith("/dev/")) continue;
            QStringList p = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            if (p.size() < 6) continue;
            QString dev = p[0], mnt = p[5];
            long long total = p[1].toLongLong(), used = p[2].toLongLong(), avail = p[3].toLongLong();
            if (!(mnt == "/" || mnt == "/mnt/sd" || mnt == "/system" || mnt == "/data")) continue;
            if (mnt == "/") dev = "eMMC (root)";
            QFrame *f = new QFrame;
            f->setObjectName("card");
            QVBoxLayout *v = new QVBoxLayout(f);
            v->setContentsMargins(10, 6, 10, 6);
            v->setSpacing(3);
            QLabel *t = new QLabel(QString("%1  →  %2").arg(dev, mnt));
            t->setObjectName("cardTitle");
            QLabel *u = new QLabel(QString("%1 / %2 GB  (%3 free)")
                                   .arg(used / 1048576.0, 0, 'f', 1)
                                   .arg(total / 1048576.0, 0, 'f', 1)
                                   .arg(avail / 1048576.0, 0, 'f', 1));
            QProgressBar *pb = new QProgressBar;
            pb->setRange(0, 100);
            pb->setValue(total > 0 ? int(100 * used / total) : 0);
            pb->setTextVisible(false);
            pb->setFixedHeight(8);
            v->addWidget(t);
            v->addWidget(u);
            v->addWidget(pb);
            storageList->addWidget(f);
        }
        if (storageList->count() == 0) {
            QLabel *l = new QLabel("No mounted storage found.");
            storageList->addWidget(l);
        }
        QLabel *sd = new QLabel(QString("SD: %1").arg(
            readFile("/proc/mounts").contains(" /mnt/sd ") ? "mounted" : "not mounted"));
        sd->setObjectName("cardSub");
        storageList->addWidget(sd);
    }

    void setBrightness(int v) {
        if (v <= 0) {
            screenOff = true;
        } else {
            screenOff = false;
            lastBrightness = v;
        }
        QFile f("/sys/class/leds/lcd-backlight/brightness");
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QByteArray::number(v) + "\n");
        }
    }

    void wakeScreen() {
        if (screenOff) {
            setBrightness(lastBrightness > 0 ? lastBrightness : 200);
        }
    }
};

static QString findTouchEvent() {
    QString all = readFile("/proc/bus/input/devices");
    const QStringList blocks = all.split("\n\n");
    for (const QString &b : blocks) {
        if (b.contains("sec_touchscreen") || b.contains("touchscreen") || b.contains("Touch")) {
            QRegularExpression re("event(\\d+)");
            auto m = re.match(b);
            if (m.hasMatch()) return "/dev/input/event" + m.captured(1);
        }
    }
    return "/dev/input/event4";
}

int main(int argc, char **argv) {
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "linuxfb:fb=/dev/fb0");
    if (qEnvironmentVariableIsEmpty("QT_QPA_GENERIC_PLUGINS"))
        qputenv("QT_QPA_GENERIC_PLUGINS", "evdevtouch");
    if (qEnvironmentVariableIsEmpty("QT_QPA_EVDEV_TOUCHSCREEN_PARAMETERS"))
        qputenv("QT_QPA_EVDEV_TOUCHSCREEN_PARAMETERS", findTouchEvent().toUtf8());
    qputenv("QT_QPA_FB_HIDECURSOR", "1");

    QApplication app(argc, argv);
    app.setApplicationName("panel");

    QString shot, runCmdStr;
    int page = 0, shotDelay = 1500;
    bool showKbd = false;
    for (int i = 1; i < argc; ++i) {
        if (QString(argv[i]) == "--screenshot" && i + 1 < argc) shot = argv[++i];
        else if (QString(argv[i]) == "--page" && i + 1 < argc) page = QString(argv[++i]).toInt();
        else if (QString(argv[i]) == "--keyboard") showKbd = true;
        else if (QString(argv[i]) == "--run" && i + 1 < argc) runCmdStr = argv[++i];
        else if (QString(argv[i]) == "--shot-delay" && i + 1 < argc) shotDelay = QString(argv[++i]).toInt();
    }

    MainWindow w;
    w.showFullScreen();
    w.setPage(page);
    w.showKeyboard(showKbd);
    if (!runCmdStr.isEmpty()) QTimer::singleShot(1200, &w, [&w, runCmdStr]() { w.runInTerminal(runCmdStr); });
    if (!shot.isEmpty()) w.screenshotAfter(shotDelay, shot);
    return app.exec();
}
