#include "networkrepairwidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QMessageBox>
#include <QProcess>
#include <QDateTime>
#include <QThread>
#include <QLineEdit>
#include <QApplication>
#include <QRegularExpression>
#include <QNetworkInterface>
#include <QTimer>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTextCodec>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

NetworkRepairWidget::NetworkRepairWidget(QWidget *parent)
    : QWidget(parent)
{
    setupUI();
    connectSignals();
    refreshAdapterList();
    
    // 检查管理员权限
#ifdef Q_OS_WIN
    bool isAdmin = false;
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION elevation;
        DWORD size = sizeof(elevation);
        if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size)) {
            isAdmin = elevation.TokenIsElevated;
        }
        CloseHandle(token);
    }
    
    if (!isAdmin) {
        appendErrorLog(QString::fromUtf8("⚠ 警告: 程序未以管理员身份运行，部分功能可能无法使用！"));
    } else {
        appendSuccessLog(QString::fromUtf8("✓ 程序以管理员身份运行"));
    }
#endif
}

NetworkRepairWidget::~NetworkRepairWidget()
{
}

void NetworkRepairWidget::setupUI()
{
    // 统一的缩放系数，方便后续整体调整 UI 大小。
    const qreal scale = 1.10;  // 适度放大 0.25 倍（约 1.25x），避免字体挤在一起

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(int(25 * scale));
    mainLayout->setContentsMargins(int(25 * scale), int(25 * scale), int(25 * scale), int(25 * scale));
    
    // 样式定义 - 根据缩放系数放大字号与内边距
    QString quickBtnStyle = QString(
        "QPushButton {"
        " background-color: #E3F2FD;"
        " color: #1565C0;"
        " border: 1px solid #90CAF9;"
        " border-radius: %1px;"
        " padding: %2px %3px;"
        " font-size: %4px;"
        " font-family: 'Microsoft YaHei';"
        " font-weight: bold;"
        " }"
        " QPushButton:hover {"
        "  background-color: #BBDEFB;"
        "  border-color: #64B5F6;"
        " }"
        " QPushButton:pressed {"
        "  background-color: #90CAF9;"
        " }"
    ).arg(int(8 * scale))          // border-radius
     .arg(int(12 * scale))         // padding-top/bottom
     .arg(int(24 * scale))         // padding-left/right
     .arg(int(18 * scale));        // font-size
    
    QString dangerBtnStyle = QString(
        "QPushButton {"
        " background-color: #FFEBEE;"
        " color: #C62828;"
        " border: 1px solid #EF9A9A;"
        " border-radius: %1px;"
        " padding: %2px %3px;"
        " font-size: %4px;"
        " font-family: 'Microsoft YaHei';"
        " font-weight: bold;"
        " }"
        " QPushButton:hover {"
        "  background-color: #FFCDD2;"
        "  border-color: #E57373;"
        " }"
        " QPushButton:pressed {"
        "  background-color: #EF9A9A;"
        " }"
    ).arg(int(8 * scale))
     .arg(int(12 * scale))
     .arg(int(24 * scale))
     .arg(int(18 * scale));

    QString fullRepairBtnStyle = QString(
        "QPushButton {"
        " background-color: #4CAF50;"
        " color: white;"
        " border: none;"
        " border-radius: %1px;"
        " padding: %2px %3px;"
        " font-size: %4px;"
        " font-family: 'Microsoft YaHei';"
        " font-weight: bold;"
        " }"
        " QPushButton:hover {"
        "  background-color: #43A047;"
        " }"
        " QPushButton:pressed {"
        "  background-color: #388E3C;"
        " }"
    ).arg(int(10 * scale))
     .arg(int(18 * scale))
     .arg(int(40 * scale))
     .arg(int(22 * scale));

    QString diagnoseBtnStyle = QString(
        "QPushButton {"
        " background-color: #FFF3E0;"
        " color: #E65100;"
        " border: 1px solid #FFCC80;"
        " border-radius: %1px;"
        " padding: %2px %3px;"
        " font-size: %4px;"
        " font-family: 'Microsoft YaHei';"
        " }"
        " QPushButton:hover {"
        "  background-color: #FFE0B2;"
        "  border-color: #FFB74D;"
        " }"
        " QPushButton:pressed {"
        "  background-color: #FFCC80;"
        " }"
    ).arg(int(8 * scale))
     .arg(int(10 * scale))
     .arg(int(20 * scale))
     .arg(int(18 * scale));

    // ========== 快速修复组 ==========
    m_groupQuickRepair = new QGroupBox(QString::fromUtf8("快速修复 (安全操作)"), this);
    m_groupQuickRepair->setStyleSheet(QString(
        "QGroupBox { font-weight: bold; font-size: %1px; font-family: 'Microsoft YaHei'; margin-top: 10px; }"
        " QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 3px 0 3px; }"
    ).arg(int(18 * scale)));
    QHBoxLayout *quickLayout = new QHBoxLayout(m_groupQuickRepair);
    quickLayout->setSpacing(int(20 * scale));
    quickLayout->setContentsMargins(int(20 * scale), int(30 * scale), int(20 * scale), int(20 * scale));

    m_btnFlushDns = new QPushButton(QString::fromUtf8("🔄 刷新DNS缓存"), this);
    m_btnFlushDns->setToolTip(QString::fromUtf8("ipconfig /flushdns\n清除本地DNS解析缓存，解决域名解析问题"));
    m_btnFlushDns->setStyleSheet(quickBtnStyle);
    quickLayout->addWidget(m_btnFlushDns);
    
    m_btnReleaseIP = new QPushButton(QString::fromUtf8("📤 释放IP地址"), this);
    m_btnReleaseIP->setToolTip(QString::fromUtf8("ipconfig /release\n释放当前DHCP获取的IP地址"));
    m_btnReleaseIP->setStyleSheet(quickBtnStyle);
    quickLayout->addWidget(m_btnReleaseIP);
    
    m_btnRenewIP = new QPushButton(QString::fromUtf8("📥 重新获取IP"), this);
    m_btnRenewIP->setToolTip(QString::fromUtf8("ipconfig /renew\n重新从DHCP服务器获取IP地址"));
    m_btnRenewIP->setStyleSheet(quickBtnStyle);
    quickLayout->addWidget(m_btnRenewIP);
    
    m_btnClearArp = new QPushButton(QString::fromUtf8("🗑 清除ARP缓存"), this);
    m_btnClearArp->setToolTip(QString::fromUtf8("arp -d *\n清除ARP地址解析缓存，解决IP-MAC映射问题"));
    m_btnClearArp->setStyleSheet(quickBtnStyle);
    quickLayout->addWidget(m_btnClearArp);
    
    m_btnClearNetBios = new QPushButton(QString::fromUtf8("🗑 清除NetBIOS"), this);
    m_btnClearNetBios->setToolTip(QString::fromUtf8("nbtstat -R\n清除NetBIOS名称缓存，解决网络邻居问题"));
    m_btnClearNetBios->setStyleSheet(quickBtnStyle);
    quickLayout->addWidget(m_btnClearNetBios);
    
    quickLayout->addStretch();
    mainLayout->addWidget(m_groupQuickRepair);
    
    // ========== 高级修复组 ==========
    m_groupAdvancedRepair = new QGroupBox(QString::fromUtf8("高级修复 (需要重启电脑)"), this);
    m_groupAdvancedRepair->setStyleSheet(QString(
        "QGroupBox { font-weight: bold; color: #C62828; font-size: %1px; margin-top: 10px; }"
        " QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 3px 0 3px; }"
    ).arg(int(18 * scale)));
    QGridLayout *advancedLayout = new QGridLayout(m_groupAdvancedRepair);
    advancedLayout->setSpacing(int(20 * scale));
    advancedLayout->setContentsMargins(int(20 * scale), int(30 * scale), int(20 * scale), int(20 * scale));
    
    m_btnResetWinsock = new QPushButton(QString::fromUtf8("⚠ 重置Winsock"), this);
    m_btnResetWinsock->setToolTip(QString::fromUtf8("netsh winsock reset\n重置Windows套接字目录\n用于修复网络协议损坏问题"));
    m_btnResetWinsock->setStyleSheet(dangerBtnStyle);
    advancedLayout->addWidget(m_btnResetWinsock, 0, 0);
    
    m_btnResetTcpIp = new QPushButton(QString::fromUtf8("⚠ 重置TCP/IP"), this);
    m_btnResetTcpIp->setToolTip(QString::fromUtf8("netsh int ip reset\n重置TCP/IP协议栈\n用于修复IP配置损坏问题"));
    m_btnResetTcpIp->setStyleSheet(dangerBtnStyle);
    advancedLayout->addWidget(m_btnResetTcpIp, 0, 1);
    
    m_btnClearRoute = new QPushButton(QString::fromUtf8("⚠ 清除路由表"), this);
    m_btnClearRoute->setToolTip(QString::fromUtf8("route -f\n清除所有路由表项\n用于修复路由问题"));
    m_btnClearRoute->setStyleSheet(dangerBtnStyle);
    advancedLayout->addWidget(m_btnClearRoute, 0, 2);
    
    // 网卡重启
    QHBoxLayout *adapterLayout = new QHBoxLayout();
    m_comboAdapter = new QComboBox(this);
    m_comboAdapter->setMinimumHeight(int(40 * scale));
    m_comboAdapter->setMinimumWidth(int(300 * scale));
    m_comboAdapter->setToolTip(QString::fromUtf8("选择要重启的网卡"));
    m_comboAdapter->setStyleSheet(QString("font-size: %1px; padding: %2px;").arg(int(16 * scale)).arg(int(5 * scale)));
    QLabel *labelAdapter = new QLabel(QString::fromUtf8("选择网卡:"), this);
    labelAdapter->setStyleSheet(QString("font-size: %1px;").arg(int(18 * scale)));
    adapterLayout->addWidget(labelAdapter);
    adapterLayout->addWidget(m_comboAdapter);
    
    m_btnRefreshAdapter = new QPushButton(QString::fromUtf8("刷新"), this);
    m_btnRefreshAdapter->setMinimumHeight(int(40 * scale));
    m_btnRefreshAdapter->setStyleSheet(QString("font-size: %1px;").arg(int(16 * scale)));
    m_btnRefreshAdapter->setMaximumWidth(int(80 * scale));
    connect(m_btnRefreshAdapter, &QPushButton::clicked, this, &NetworkRepairWidget::refreshAdapterList);
    adapterLayout->addWidget(m_btnRefreshAdapter);
    
    m_btnResetAdapter = new QPushButton(QString::fromUtf8("🔌 重启网卡"), this);
    m_btnResetAdapter->setToolTip(QString::fromUtf8("禁用后重新启用选中的网卡\n可解决网卡连接问题"));
    m_btnResetAdapter->setStyleSheet(quickBtnStyle);
    adapterLayout->addWidget(m_btnResetAdapter);
    adapterLayout->addStretch();
    
    advancedLayout->addLayout(adapterLayout, 1, 0, 1, 4);
    
    mainLayout->addWidget(m_groupAdvancedRepair);
    
    // ========== 一键修复组 ==========
    m_groupFullRepair = new QGroupBox(QString::fromUtf8("一键修复"), this);
    m_groupFullRepair->setStyleSheet(QString(
        "QGroupBox { font-weight: bold; font-size: %1px; margin-top: 10px; }"
        " QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 3px 0 3px; }"
    ).arg(int(18 * scale)));
    QVBoxLayout *fullLayout = new QVBoxLayout(m_groupFullRepair);
    fullLayout->setContentsMargins(int(20 * scale), int(30 * scale), int(20 * scale), int(20 * scale));
    
    m_checkIncludeReset = new QCheckBox(QString::fromUtf8("包含高级修复项 (Winsock/TCP/IP/路由表重置，需重启)"), this);
    m_checkIncludeReset->setStyleSheet(QString("color: #C62828; font-size: %1px;").arg(int(16 * scale)));
    fullLayout->addWidget(m_checkIncludeReset);
    
    m_btnFullRepair = new QPushButton(QString::fromUtf8("🔧 一键完整修复"), this);
    m_btnFullRepair->setToolTip(QString::fromUtf8("依次执行所有网络修复命令"));
    m_btnFullRepair->setStyleSheet(fullRepairBtnStyle);
    fullLayout->addWidget(m_btnFullRepair);
    
    mainLayout->addWidget(m_groupFullRepair);
    
    // ========== 网络诊断组 ==========
    m_groupDiagnose = new QGroupBox(QString::fromUtf8("网络诊断"), this);
    m_groupDiagnose->setStyleSheet(QString(
        "QGroupBox { font-weight: bold; font-size: %1px; margin-top: 10px; }"
        " QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 3px 0 3px; }"
    ).arg(int(18 * scale)));
    QHBoxLayout *diagnoseLayout = new QHBoxLayout(m_groupDiagnose);
    diagnoseLayout->setContentsMargins(int(20 * scale), int(30 * scale), int(20 * scale), int(20 * scale));
    
    QLabel *labelTarget = new QLabel(QString::fromUtf8("目标地址:"), this);
    labelTarget->setStyleSheet(QString("font-size: %1px;").arg(int(18 * scale)));
    diagnoseLayout->addWidget(labelTarget);
    
    m_editTarget = new QLineEdit(this);
    m_editTarget->setPlaceholderText(QString::fromUtf8("输入IP或域名，如: 8.8.8.8 或 www.baidu.com"));
    m_editTarget->setMinimumWidth(int(300 * scale));
    m_editTarget->setMinimumHeight(int(40 * scale));
    m_editTarget->setStyleSheet(QString("font-size: %1px; padding: %2px;").arg(int(16 * scale)).arg(int(5 * scale)));
    diagnoseLayout->addWidget(m_editTarget);
    
    m_btnPing = new QPushButton(QString::fromUtf8("Ping测试"), this);
    m_btnPing->setToolTip(QString::fromUtf8("测试目标主机连通性"));
    m_btnPing->setStyleSheet(diagnoseBtnStyle);
    diagnoseLayout->addWidget(m_btnPing);
    
    m_btnTraceroute = new QPushButton(QString::fromUtf8("路由追踪"), this);
    m_btnTraceroute->setToolTip(QString::fromUtf8("tracert - 追踪到目标的路由路径"));
    m_btnTraceroute->setStyleSheet(diagnoseBtnStyle);
    diagnoseLayout->addWidget(m_btnTraceroute);
    
    m_btnNslookup = new QPushButton(QString::fromUtf8("DNS查询"), this);
    m_btnNslookup->setToolTip(QString::fromUtf8("nslookup - 查询域名DNS解析"));
    m_btnNslookup->setStyleSheet(diagnoseBtnStyle);
    diagnoseLayout->addWidget(m_btnNslookup);
    
    m_btnNetstat = new QPushButton(QString::fromUtf8("网络连接"), this);
    m_btnNetstat->setToolTip(QString::fromUtf8("netstat - 查看当前网络连接状态"));
    m_btnNetstat->setStyleSheet(diagnoseBtnStyle);
    diagnoseLayout->addWidget(m_btnNetstat);
    
    diagnoseLayout->addStretch();
    mainLayout->addWidget(m_groupDiagnose);
    
    // ========== 日志组 ==========
    m_groupLog = new QGroupBox(QString::fromUtf8("执行日志"), this);
    m_groupLog->setStyleSheet(QString(
        "QGroupBox { font-weight: bold; font-size: %1px; margin-top: 10px; }"
        " QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 3px 0 3px; }"
    ).arg(int(18 * scale)));
    QVBoxLayout *logLayout = new QVBoxLayout(m_groupLog);
    logLayout->setContentsMargins(int(20 * scale), int(30 * scale), int(20 * scale), int(20 * scale));
    
    m_textLog = new QTextEdit(this);
    m_textLog->setReadOnly(true);
    m_textLog->setMinimumHeight(int(180 * scale));
    m_textLog->setStyleSheet(QString("QTextEdit { font-family: Consolas, 'Microsoft YaHei'; font-size: %1px; }").arg(int(18 * scale)));
    logLayout->addWidget(m_textLog);
    
    QHBoxLayout *logBtnLayout = new QHBoxLayout();
    m_btnClearLog = new QPushButton(QString::fromUtf8("清除日志"), this);
    m_btnClearLog->setStyleSheet(QString("font-size: %1px; padding: %2px %3px;").arg(int(16 * scale)).arg(int(8 * scale)).arg(int(16 * scale)));
    logBtnLayout->addWidget(m_btnClearLog);
    logBtnLayout->addStretch();
    logLayout->addLayout(logBtnLayout);
    
    mainLayout->addWidget(m_groupLog);
}

void NetworkRepairWidget::connectSignals()
{
    // 快速修复
    connect(m_btnFlushDns, &QPushButton::clicked, this, &NetworkRepairWidget::onFlushDns);
    connect(m_btnReleaseIP, &QPushButton::clicked, this, &NetworkRepairWidget::onReleaseIP);
    connect(m_btnRenewIP, &QPushButton::clicked, this, &NetworkRepairWidget::onRenewIP);
    connect(m_btnClearArp, &QPushButton::clicked, this, &NetworkRepairWidget::onClearArp);
    connect(m_btnClearNetBios, &QPushButton::clicked, this, &NetworkRepairWidget::onClearNetBios);
    
    // 高级修复
    connect(m_btnResetWinsock, &QPushButton::clicked, this, &NetworkRepairWidget::onResetWinsock);
    connect(m_btnResetTcpIp, &QPushButton::clicked, this, &NetworkRepairWidget::onResetTcpIp);
    connect(m_btnClearRoute, &QPushButton::clicked, this, &NetworkRepairWidget::onClearRoute);
    connect(m_btnResetAdapter, &QPushButton::clicked, this, &NetworkRepairWidget::onResetAdapter);
    
    // 一键修复
    connect(m_btnFullRepair, &QPushButton::clicked, this, &NetworkRepairWidget::onFullRepair);
    
    // 网络诊断
    connect(m_btnPing, &QPushButton::clicked, this, &NetworkRepairWidget::onPingTest);
    connect(m_btnTraceroute, &QPushButton::clicked, this, &NetworkRepairWidget::onTraceroute);
    connect(m_btnNslookup, &QPushButton::clicked, this, &NetworkRepairWidget::onNslookup);
    connect(m_btnNetstat, &QPushButton::clicked, this, &NetworkRepairWidget::onNetstat);
    
    // 日志
    connect(m_btnClearLog, &QPushButton::clicked, this, &NetworkRepairWidget::onClearLog);
}

void NetworkRepairWidget::appendLog(const QString &message)
{
    QString timestamp = QDateTime::currentDateTime().toString("[hh:mm:ss] ");
    m_textLog->append(timestamp + message);
}

void NetworkRepairWidget::appendErrorLog(const QString &error)
{
    QString timestamp = QDateTime::currentDateTime().toString("[hh:mm:ss] ");
    m_textLog->append(QString("<span style='color:#C62828;'>%1%2</span>").arg(timestamp, error));
}

void NetworkRepairWidget::appendSuccessLog(const QString &message)
{
    QString timestamp = QDateTime::currentDateTime().toString("[hh:mm:ss] ");
    m_textLog->append(QString("<span style='color:#2E7D32;'>%1%2</span>").arg(timestamp, message));
}

bool NetworkRepairWidget::executeCommand(const QString &command, const QString &description, bool showOutput)
{
    appendLog(QString::fromUtf8("▶ 执行: %1").arg(description));
    appendLog(QString::fromUtf8("  命令: %1").arg(command));
    
    QApplication::processEvents();
    
#ifdef Q_OS_WIN
    QProcess process;
    process.start("cmd.exe", QStringList() << "/c" << command);
    
    // 使用QEventLoop实现非阻塞等待，保持UI流畅
    QEventLoop loop;
    connect(&process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            &loop, &QEventLoop::quit);
    connect(&process, &QProcess::errorOccurred,
            &loop, &QEventLoop::quit);
            
    // 设置超时保护
    QTimer timer;
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(120000); // 120秒超时
    
    loop.exec();
    
    if (process.state() == QProcess::Running) {
        process.kill();
        appendErrorLog(QString::fromUtf8("✗ %1 执行超时").arg(description));
        return false;
    }
    
    QByteArray rawOutput = process.readAllStandardOutput();
    QByteArray rawError = process.readAllStandardError();
    
#ifdef Q_OS_WIN
    auto decodeWithFallback = [](const QByteArray &data) -> QString {
        if (data.isEmpty()) {
            return QString();
        }

        // 首选 UTF-8 解码
        QString utf8 = QString::fromUtf8(data);
        bool utf8HasReplacement = utf8.contains(QChar(0xFFFD));

        // 再尝试 GBK（CP936）解码
        QTextCodec *gbkCodec = QTextCodec::codecForName("GBK");
        if (!gbkCodec) {
            return utf8;
        }
        QString gbk = gbkCodec->toUnicode(data);
        bool gbkHasReplacement = gbk.contains(QChar(0xFFFD));

        // 选择“看起来更正常”的结果：优先没有替换符的；都没有就优先 UTF‑8
        if (!utf8HasReplacement && gbkHasReplacement) {
            return utf8;
        }
        if (utf8HasReplacement && !gbkHasReplacement) {
            return gbk;
        }
        if (!utf8HasReplacement && !gbkHasReplacement) {
            return utf8; // 都正常，优先 UTF‑8
        }
        // 都有替换符，就返回 UTF‑8 版本避免过度“乱字”
        return utf8;
    };

    QString output   = decodeWithFallback(rawOutput);
    QString errorStr = decodeWithFallback(rawError);
#else
    QString output   = QString::fromLocal8Bit(rawOutput);
    QString errorStr = QString::fromLocal8Bit(rawError);
#endif
    
    int exitCode = process.exitCode();
    
    if (showOutput && !output.trimmed().isEmpty()) {
        // 限制输出长度
        QString trimmedOutput = output.trimmed();
        if (trimmedOutput.length() > 500) {
            trimmedOutput = trimmedOutput.left(500) + "\n... (输出已截断)";
        }
        appendLog(QString::fromUtf8("  输出:\n%1").arg(trimmedOutput));
    }
    
    // netsh int ip reset 等命令可能因为个别项“拒绝访问”返回 1，但大部分重置已完成，
    // 如果标准输出里包含“完成”或“成功”等关键字，就不算完全失败
    bool hasSuccessIndicator = output.contains(QString::fromUtf8("完成")) ||
                               output.contains(QString::fromUtf8("成功")) ||
                               output.contains(QString::fromLatin1("successfully")) ||
                               output.contains(QString::fromLatin1("completed"));

    if (exitCode != 0 && !hasSuccessIndicator) {
        if (!errorStr.trimmed().isEmpty()) {
            appendErrorLog(QString::fromUtf8("  错误: %1").arg(errorStr.trimmed()));
        }
        appendErrorLog(QString::fromUtf8("✗ %1 执行失败 (返回码: %2)").arg(description).arg(exitCode));
        return false;
    }

    // 有错误输出但有成功标识，显示警告但不算失败
    if (!errorStr.trimmed().isEmpty()) {
        appendLog(QString::fromUtf8("  警告: %1").arg(errorStr.trimmed()));
    }
    
    appendSuccessLog(QString::fromUtf8("✓ %1 执行成功").arg(description));
    return true;
#else
    appendErrorLog(QString::fromUtf8("此功能仅支持Windows系统"));
    return false;
#endif
}

void NetworkRepairWidget::refreshAdapterList()
{
    m_comboAdapter->clear();
    
    // 使用Qt原生API获取网卡列表（速度快、无编码问题）
    QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    
    for (const QNetworkInterface &iface : interfaces) {
        // 过滤掉回环接口
        if (iface.flags() & QNetworkInterface::IsLoopBack) {
            continue;
        }
        
        // 获取人类可读的接口名称
        QString name = iface.humanReadableName();
        if (name.isEmpty()) {
            name = iface.name();
        }
        
        if (!name.isEmpty()) {
            QString displayName = name;
            QString status;
            
            // 判断状态：
            // IsRunning = 网卡有活动连接（已连接）
            // IsUp but not IsRunning = 网卡已启用但无连接（未连接）
            // 注意：QNetworkInterface 无法检测已禁用的网卡
            if (iface.flags() & QNetworkInterface::IsRunning) {
                status = QString::fromUtf8(" [已连接]");
            } else if (iface.flags() & QNetworkInterface::IsUp) {
                status = QString::fromUtf8(" [未连接]");
            } else {
                status = QString::fromUtf8(" [未连接]");
            }
            
            displayName += status;
            m_comboAdapter->addItem(displayName, name);
        }
    }
    
    if (m_comboAdapter->count() == 0) {
        m_comboAdapter->addItem(QString::fromUtf8("未找到网卡"));
        appendErrorLog(QString::fromUtf8("未能检测到网卡"));
    } else {
        appendLog(QString::fromUtf8("找到 %1 个网卡").arg(m_comboAdapter->count()));
    }
}

// ==================== 槽函数实现 ====================

void NetworkRepairWidget::onFlushDns()
{
    executeCommand("ipconfig /flushdns", QString::fromUtf8("刷新DNS缓存"));
}

void NetworkRepairWidget::onReleaseIP()
{
    executeCommand("ipconfig /release", QString::fromUtf8("释放IP地址"));
}

void NetworkRepairWidget::onRenewIP()
{
    executeCommand("ipconfig /renew", QString::fromUtf8("重新获取IP地址"));
}

void NetworkRepairWidget::onClearArp()
{
    executeCommand("arp -d *", QString::fromUtf8("清除ARP缓存"));
}

void NetworkRepairWidget::onClearNetBios()
{
    // 32位进程需要通过 Sysnative 访问64位 System32 中的 nbtstat.exe
    // 先尝试 Sysnative 路径（32位进程在64位Windows上），失败则用普通命令
    QString cmd = "C:\\Windows\\Sysnative\\nbtstat.exe -R";
    if (!executeCommand(cmd, QString::fromUtf8("清除NetBIOS缓存"))) {
        // Sysnative 不存在（可能是64位进程或32位系统），回退到直接调用
        executeCommand("C:\\Windows\\System32\\nbtstat.exe -R", QString::fromUtf8("清除NetBIOS缓存（回退）"));
    }
}

void NetworkRepairWidget::onResetWinsock()
{
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认操作"),
        QString::fromUtf8("重置Winsock目录将重置Windows网络套接字。\n\n"
                          "⚠ 需要重启电脑才能完全生效！\n\n确定要继续吗？"),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        if (executeCommand("netsh winsock reset", QString::fromUtf8("重置Winsock目录"))) {
            QMessageBox::information(this, QString::fromUtf8("提示"),
                QString::fromUtf8("Winsock重置完成！\n\n请重启电脑使更改生效。"));
        }
    }
}

void NetworkRepairWidget::onResetTcpIp()
{
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认操作"),
        QString::fromUtf8("重置TCP/IP协议栈将重置所有IP配置。\n\n"
                          "⚠ 需要重启电脑才能完全生效！\n\n确定要继续吗？"),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        if (executeCommand("netsh int ip reset", QString::fromUtf8("重置TCP/IP协议栈"))) {
            QMessageBox::information(this, QString::fromUtf8("提示"),
                QString::fromUtf8("TCP/IP重置完成！\n\n请重启电脑使更改生效。"));
        }
    }
}

void NetworkRepairWidget::onClearRoute()
{
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认操作"),
        QString::fromUtf8("清除路由表将删除所有手动添加的路由。\n\n"
                          "⚠ 网络可能暂时中断！\n⚠ 建议重启电脑恢复默认路由。\n\n确定要继续吗？"),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        executeCommand("route -f", QString::fromUtf8("清除路由表"));
    }
}

void NetworkRepairWidget::onResetAdapter()
{
    // 获取存储的原始网卡名称（不带状态标记）
    QString adapterName = m_comboAdapter->currentData().toString();
    if (adapterName.isEmpty()) {
        adapterName = m_comboAdapter->currentText();
        // 移除状态标记
        adapterName = adapterName.replace(QRegularExpression(QString::fromUtf8(" \\[.*\\]$")), "");
    }
    
    if (adapterName.isEmpty() || adapterName == QString::fromUtf8("未找到网卡")) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
            QString::fromUtf8("请先选择有效的网卡！"));
        return;
    }
    
    appendLog(QString::fromUtf8("正在重启网卡: %1").arg(adapterName));
    
    QString disableCmd = QString("netsh interface set interface \"%1\" admin=disable").arg(adapterName);
    if (!executeCommand(disableCmd, QString::fromUtf8("禁用网卡"), false)) {
        return;
    }
    
    QThread::msleep(1500);
    QApplication::processEvents();
    
    QString enableCmd = QString("netsh interface set interface \"%1\" admin=enable").arg(adapterName);
    executeCommand(enableCmd, QString::fromUtf8("启用网卡"), false);
    
    appendSuccessLog(QString::fromUtf8("网卡重启完成"));
    
    // 刷新网卡列表
    refreshAdapterList();
}

void NetworkRepairWidget::onFullRepair()
{
    // 先弹出一个选择对话框，让用户勾选本次要执行的修复项
    QDialog dialog(this);
    dialog.setWindowTitle(QString::fromUtf8("一键完整修复 - 选择要执行的项目"));

    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    QLabel *introLabel = new QLabel(QString::fromUtf8(
        "请选择本次要执行的修复操作：\n"
        "（默认勾选推荐的快速修复，高级修复会提示需要重启电脑）"), &dialog);
    introLabel->setWordWrap(true);
    layout->addWidget(introLabel);

    // 快速修复选项
    QGroupBox *quickGroup = new QGroupBox(QString::fromUtf8("快速修复（推荐全部勾选）"), &dialog);
    QVBoxLayout *quickLayout = new QVBoxLayout(quickGroup);
    QCheckBox *cbFlushDns = new QCheckBox(QString::fromUtf8("刷新DNS缓存 (ipconfig /flushdns)"), quickGroup);
    QCheckBox *cbClearArp = new QCheckBox(QString::fromUtf8("清除ARP缓存 (arp -d *)"), quickGroup);
    QCheckBox *cbClearNetbios = new QCheckBox(QString::fromUtf8("清除NetBIOS缓存 (nbtstat -R)"), quickGroup);
    QCheckBox *cbReleaseIp = new QCheckBox(QString::fromUtf8("释放IP地址 (ipconfig /release)"), quickGroup);
    QCheckBox *cbRenewIp = new QCheckBox(QString::fromUtf8("重新获取IP地址 (ipconfig /renew)"), quickGroup);
    cbFlushDns->setChecked(true);
    cbClearArp->setChecked(true);
    cbClearNetbios->setChecked(true);
    cbReleaseIp->setChecked(true);
    cbRenewIp->setChecked(true);
    quickLayout->addWidget(cbFlushDns);
    quickLayout->addWidget(cbClearArp);
    quickLayout->addWidget(cbClearNetbios);
    quickLayout->addWidget(cbReleaseIp);
    quickLayout->addWidget(cbRenewIp);
    layout->addWidget(quickGroup);

    // 高级修复选项
    QGroupBox *advancedGroup = new QGroupBox(QString::fromUtf8("高级修复（可能影响较大，执行后通常需要重启电脑）"), &dialog);
    QVBoxLayout *advLayout = new QVBoxLayout(advancedGroup);
    QCheckBox *cbWinsock = new QCheckBox(QString::fromUtf8("重置Winsock目录 (netsh winsock reset)"), advancedGroup);
    QCheckBox *cbTcpIp = new QCheckBox(QString::fromUtf8("重置TCP/IP协议栈 (netsh int ip reset)"), advancedGroup);
    QCheckBox *cbRoute = new QCheckBox(QString::fromUtf8("清除路由表 (route -f)"), advancedGroup);
    // 用原来勾选框的状态作为高级选项的默认值
    bool includeAdvancedDefault = m_checkIncludeReset->isChecked();
    cbWinsock->setChecked(includeAdvancedDefault);
    cbTcpIp->setChecked(includeAdvancedDefault);
    cbRoute->setChecked(includeAdvancedDefault);

    QLabel *advHint = new QLabel(QString::fromUtf8(
        "⚠ 高级修复会修改系统网络协议栈配置，建议在网络问题较严重时再使用，且执行后重启电脑。"),
        advancedGroup);
    advHint->setWordWrap(true);

    advLayout->addWidget(cbWinsock);
    advLayout->addWidget(cbTcpIp);
    advLayout->addWidget(cbRoute);
    advLayout->addWidget(advHint);
    layout->addWidget(advancedGroup);

    // 确认/取消按钮
    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttonBox);

    if (dialog.exec() != QDialog::Accepted) {
        return; // 用户取消
    }

    struct RepairCmd {
        QString command;
        QString description;
        bool   isAdvanced;
    };

    QList<RepairCmd> cmds;
    if (cbFlushDns->isChecked()) {
        cmds.append({"ipconfig /flushdns", QString::fromUtf8("刷新DNS缓存"), false});
    }
    if (cbClearArp->isChecked()) {
        cmds.append({"arp -d *", QString::fromUtf8("清除ARP缓存"), false});
    }
    if (cbClearNetbios->isChecked()) {
        // 32位进程需要通过 Sysnative 访问64位 System32 中的 nbtstat.exe
        cmds.append({"C:\\Windows\\Sysnative\\nbtstat.exe -R", QString::fromUtf8("清除NetBIOS缓存"), false});
    }
    if (cbReleaseIp->isChecked()) {
        cmds.append({"ipconfig /release", QString::fromUtf8("释放IP地址"), false});
    }
    if (cbRenewIp->isChecked()) {
        cmds.append({"ipconfig /renew", QString::fromUtf8("重新获取IP地址"), false});
    }
    if (cbWinsock->isChecked()) {
        cmds.append({"netsh winsock reset", QString::fromUtf8("重置Winsock目录"), true});
    }
    if (cbTcpIp->isChecked()) {
        cmds.append({"netsh int ip reset", QString::fromUtf8("重置TCP/IP协议栈"), true});
    }
    if (cbRoute->isChecked()) {
        cmds.append({"route -f", QString::fromUtf8("清除路由表"), true});
    }

    if (cmds.isEmpty()) {
        QMessageBox::information(this, QString::fromUtf8("提示"),
                                 QString::fromUtf8("未选择任何修复项目，本次操作已取消。"));
        return;
    }

    // 更新主界面勾选状态：只要选择了任一高级项目，就勾上“包含高级修复项”
    bool includeAdvanced = cbWinsock->isChecked() || cbTcpIp->isChecked() || cbRoute->isChecked();
    m_checkIncludeReset->setChecked(includeAdvanced);

    appendLog(QString::fromUtf8("================== 开始完整网络修复 =================="));

    int successCount = 0;
    int totalCommands = cmds.size();

    bool hasAdvanced = false;
    for (const RepairCmd &c : cmds) {
        if (executeCommand(c.command, c.description, false)) {
            successCount++;
        }
        if (c.isAdvanced) {
            hasAdvanced = true;
        }
    }

    appendLog(QString::fromUtf8("================== 完整修复完成 =================="));
    appendLog(QString::fromUtf8("成功执行: %1/%2 个命令").arg(successCount).arg(totalCommands));

    QString resultMsg = QString::fromUtf8("网络修复完成！\n\n成功执行 %1/%2 个命令。")
        .arg(successCount).arg(totalCommands);

    if (hasAdvanced) {
        resultMsg += QString::fromUtf8("\n\n⚠ 已执行高级修复操作，请尽快重启电脑使所有更改生效！");
    }

    QMessageBox::information(this, QString::fromUtf8("完成"), resultMsg);
}

void NetworkRepairWidget::onPingTest()
{
    QString target = m_editTarget->text().trimmed();
    if (target.isEmpty()) {
        target = "8.8.8.8";
        m_editTarget->setText(target);
    }
    
    executeCommand(QString("ping -n 4 %1").arg(target), 
        QString::fromUtf8("Ping测试 %1").arg(target));
}

void NetworkRepairWidget::onTraceroute()
{
    QString target = m_editTarget->text().trimmed();
    if (target.isEmpty()) {
        target = "8.8.8.8";
        m_editTarget->setText(target);
    }
    
    appendLog(QString::fromUtf8("路由追踪可能需要较长时间，请耐心等待..."));
    executeCommand(QString("tracert -d -h 15 %1").arg(target), 
        QString::fromUtf8("路由追踪 %1").arg(target));
}

void NetworkRepairWidget::onNslookup()
{
    QString target = m_editTarget->text().trimmed();
    if (target.isEmpty()) {
        target = "www.baidu.com";
        m_editTarget->setText(target);
    }
    
    executeCommand(QString("nslookup %1").arg(target), 
        QString::fromUtf8("DNS查询 %1").arg(target));
}

void NetworkRepairWidget::onNetstat()
{
    executeCommand("netstat -an", QString::fromUtf8("查看网络连接状态"));
}

void NetworkRepairWidget::onClearLog()
{
    m_textLog->clear();
}
