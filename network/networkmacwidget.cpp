#include "networkmacwidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QMessageBox>
#include <QInputDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QCoreApplication>
#include <QDateTime>
#include <QRegularExpression>
#include <QProcess>
#include <QDialog>
#include <QTextEdit>
#include <QApplication>
#include <QClipboard>
#include <QFont>
#include <QTextCodec>
#include <QThread>
#include <QSet>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

NetworkMacWidget::NetworkMacWidget(QWidget *parent)
    : QWidget(parent)
    , m_manager(new NetworkMacManager(this))
{
    setupUI();
    connectSignals();
}

NetworkMacWidget::~NetworkMacWidget()
{
}

void NetworkMacWidget::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    
    // ========== 配置方案组 ==========
    m_groupProfile = new QGroupBox(QString::fromUtf8("配置方案"), this);
    QHBoxLayout *profileLayout = new QHBoxLayout(m_groupProfile);
    
    profileLayout->addWidget(new QLabel(QString::fromUtf8("选择方案:"), this));
    m_comboProfile = new QComboBox(this);
    m_comboProfile->setMinimumWidth(200);
    profileLayout->addWidget(m_comboProfile);
    
    // 样式表定义
    QString mainBtnStyle = R"(
        QPushButton {
            background-color: #0078D4;
            color: white;
            border: none;
            border-radius: 4px;
            padding: 5px 15px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #106EBE;
        }
        QPushButton:pressed {
            background-color: #005A9E;
        }
    )";

    QString actionBtnStyle = R"(
        QPushButton {
            background-color: white;
            color: #333333;
            border: 1px solid #CCCCCC;
            border-radius: 4px;
            padding: 5px 10px;
        }
        QPushButton:hover {
            background-color: #F3F3F3;
            border-color: #999999;
        }
        QPushButton:pressed {
            background-color: #E5E5E5;
        }
    )";
    
    QString successBtnStyle = R"(
        QPushButton {
            background-color: #107C10;
            color: white;
            border: none;
            border-radius: 4px;
            padding: 5px 10px;
        }
        QPushButton:hover {
            background-color: #0B6A0B;
        }
        QPushButton:pressed {
            background-color: #094E09;
        }
    )";

    QString warningBtnStyle = R"(
        QPushButton {
            background-color: #FFB900;
            color: black;
            border: none;
            border-radius: 4px;
            padding: 5px 10px;
        }
        QPushButton:hover {
            background-color: #D19800;
        }
        QPushButton:pressed {
            background-color: #A47600;
        }
    )";

    m_btnApplyProfile = new QPushButton(QString::fromUtf8("应用配置"), this);
    m_btnApplyProfile->setMinimumSize(100, 30);
    m_btnApplyProfile->setToolTip(QString::fromUtf8("一键应用选中的配置方案"));
    m_btnApplyProfile->setStyleSheet(mainBtnStyle);
    profileLayout->addWidget(m_btnApplyProfile);
    
    m_labelProfileDesc = new QLabel(this);
    m_labelProfileDesc->setStyleSheet("color: gray;");
    profileLayout->addWidget(m_labelProfileDesc);
    
    profileLayout->addStretch();
    mainLayout->addWidget(m_groupProfile);
    
    // ========== 网卡选择组 ==========
    m_groupAdapter = new QGroupBox(QString::fromUtf8("网卡选择"), this);
    QHBoxLayout *adapterLayout = new QHBoxLayout(m_groupAdapter);
    
    adapterLayout->addWidget(new QLabel(QString::fromUtf8("选择网卡:"), this));
    m_comboAdapter = new QComboBox(this);
    m_comboAdapter->setMinimumWidth(250);
    adapterLayout->addWidget(m_comboAdapter);
    
    m_btnRefreshAdapters = new QPushButton(QString::fromUtf8("刷新网卡"), this);
    m_btnRefreshAdapters->setToolTip(QString::fromUtf8("刷新系统网卡列表"));
    adapterLayout->addWidget(m_btnRefreshAdapters);
    
    m_btnViewCurrentIP = new QPushButton(QString::fromUtf8("查看当前IP"), this);
    m_btnViewCurrentIP->setToolTip(QString::fromUtf8("查看当前网络配置"));
    adapterLayout->addWidget(m_btnViewCurrentIP);
    
    adapterLayout->addStretch();
    mainLayout->addWidget(m_groupAdapter);
    
    // ========== 配置详情（IP和MAC）==========
    QHBoxLayout *detailLayout = new QHBoxLayout();
    
    // IP配置组
    m_groupIpConfig = new QGroupBox(QString::fromUtf8("IP配置"), this);
    QFormLayout *ipFormLayout = new QFormLayout(m_groupIpConfig);
    
    m_comboIpMode = new QComboBox(this);
    m_comboIpMode->addItem(QString::fromUtf8("静态IP"), "static");
    m_comboIpMode->addItem(QString::fromUtf8("DHCP自动获取"), "dhcp");
    ipFormLayout->addRow(QString::fromUtf8("IP模式:"), m_comboIpMode);
    
    m_editIpAddress = new QLineEdit(this);
    m_editIpAddress->setPlaceholderText("192.168.1.100");
    ipFormLayout->addRow(QString::fromUtf8("IP地址:"), m_editIpAddress);
    
    m_editSubnetMask = new QLineEdit(this);
    m_editSubnetMask->setPlaceholderText("255.255.255.0");
    ipFormLayout->addRow(QString::fromUtf8("子网掩码:"), m_editSubnetMask);
    
    m_editGateway = new QLineEdit(this);
    m_editGateway->setPlaceholderText("192.168.1.1");
    ipFormLayout->addRow(QString::fromUtf8("默认网关:"), m_editGateway);
    
    m_editDnsPrimary = new QLineEdit(this);
    m_editDnsPrimary->setPlaceholderText("8.8.8.8");
    ipFormLayout->addRow(QString::fromUtf8("首选DNS:"), m_editDnsPrimary);
    
    m_editDnsSecondary = new QLineEdit(this);
    m_editDnsSecondary->setPlaceholderText("8.8.4.4");
    ipFormLayout->addRow(QString::fromUtf8("备用DNS:"), m_editDnsSecondary);
    
    detailLayout->addWidget(m_groupIpConfig);
    
    // MAC配置组
    m_groupMacConfig = new QGroupBox(QString::fromUtf8("MAC配置"), this);
    QVBoxLayout *macLayout = new QVBoxLayout(m_groupMacConfig);
    
    QFormLayout *macFormLayout = new QFormLayout();
    m_editMacAddress = new QLineEdit(this);
    m_editMacAddress->setPlaceholderText("00:1A:2B:3C:4D:5E");
    macFormLayout->addRow(QString::fromUtf8("MAC地址:"), m_editMacAddress);
    macLayout->addLayout(macFormLayout);
    
    m_checkChangeMac = new QCheckBox(QString::fromUtf8("修改MAC地址"), this);
    macLayout->addWidget(m_checkChangeMac);
    
    macLayout->addStretch();
    detailLayout->addWidget(m_groupMacConfig);
    
    mainLayout->addLayout(detailLayout);
    
    // ========== 操作按钮组 ==========
    QGroupBox *groupActions = new QGroupBox(QString::fromUtf8("操作"), this);
    QHBoxLayout *actionsLayout = new QHBoxLayout(groupActions);
    
    m_btnApplyManual = new QPushButton(QString::fromUtf8("手动应用配置"), this);
    m_btnApplyManual->setMinimumSize(120, 30);
    m_btnApplyManual->setToolTip(QString::fromUtf8("应用上方填写的IP和MAC配置"));
    m_btnApplyManual->setStyleSheet(warningBtnStyle);
    actionsLayout->addWidget(m_btnApplyManual);
    
    m_btnSetDHCP = new QPushButton(QString::fromUtf8("设置DHCP"), this);
    m_btnSetDHCP->setMinimumSize(100, 30);
    m_btnSetDHCP->setToolTip(QString::fromUtf8("快速设置为DHCP自动获取"));
    m_btnSetDHCP->setStyleSheet(actionBtnStyle);
    actionsLayout->addWidget(m_btnSetDHCP);
    
    m_btnRestoreMac = new QPushButton(QString::fromUtf8("恢复原始MAC"), this);
    m_btnRestoreMac->setMinimumSize(120, 30);
    m_btnRestoreMac->setToolTip(QString::fromUtf8("删除自定义MAC,恢复网卡原始MAC地址"));
    m_btnRestoreMac->setStyleSheet(actionBtnStyle);
    actionsLayout->addWidget(m_btnRestoreMac);
    
    m_btnEnableMacModify = new QPushButton(QString::fromUtf8("启用MAC修改功能"), this);
    m_btnEnableMacModify->setMinimumSize(130, 30);
    m_btnEnableMacModify->setToolTip(QString::fromUtf8("为网卡添加MAC地址修改功能(某些网卡默认不支持)"));
    m_btnEnableMacModify->setStyleSheet(actionBtnStyle);
    actionsLayout->addWidget(m_btnEnableMacModify);
    
    m_btnSetMacOnly = new QPushButton(QString::fromUtf8("仅修改MAC"), this);
    m_btnSetMacOnly->setMinimumSize(100, 30);
    m_btnSetMacOnly->setToolTip(QString::fromUtf8("只修改MAC地址，不修改IP配置"));
    m_btnSetMacOnly->setStyleSheet(successBtnStyle);
    actionsLayout->addWidget(m_btnSetMacOnly);
    
    actionsLayout->addStretch();
    mainLayout->addWidget(groupActions);
    
    // ========== 配置管理组 ==========
    m_groupConfigManage = new QGroupBox(QString::fromUtf8("配置管理"), this);
    QHBoxLayout *configManageLayout = new QHBoxLayout(m_groupConfigManage);
    
    m_btnSaveAsProfile = new QPushButton(QString::fromUtf8("保存为新方案"), this);
    m_btnSaveAsProfile->setToolTip(QString::fromUtf8("将当前配置保存为新的配置方案"));
    configManageLayout->addWidget(m_btnSaveAsProfile);
    
    m_btnUpdateProfile = new QPushButton(QString::fromUtf8("更新当前方案"), this);
    m_btnUpdateProfile->setToolTip(QString::fromUtf8("更新选中的配置方案"));
    configManageLayout->addWidget(m_btnUpdateProfile);
    
    m_btnDeleteProfile = new QPushButton(QString::fromUtf8("删除方案"), this);
    m_btnDeleteProfile->setToolTip(QString::fromUtf8("删除选中的配置方案"));
    configManageLayout->addWidget(m_btnDeleteProfile);
    
    m_btnReloadConfig = new QPushButton(QString::fromUtf8("重新加载配置"), this);
    m_btnReloadConfig->setToolTip(QString::fromUtf8("从文件重新加载配置"));
    configManageLayout->addWidget(m_btnReloadConfig);
    
    m_btnOpenConfigFile = new QPushButton(QString::fromUtf8("打开配置文件"), this);
    m_btnOpenConfigFile->setToolTip(QString::fromUtf8("在默认编辑器中打开配置文件"));
    configManageLayout->addWidget(m_btnOpenConfigFile);
    
    configManageLayout->addStretch();
    mainLayout->addWidget(m_groupConfigManage);
    
    // ========== 操作日志组 ==========
    m_groupLog = new QGroupBox(QString::fromUtf8("操作日志"), this);
    QVBoxLayout *logLayout = new QVBoxLayout(m_groupLog);
    
    m_textLog = new QTextEdit(this);
    m_textLog->setReadOnly(true);
    m_textLog->setMinimumHeight(150);
    logLayout->addWidget(m_textLog);
    
    QHBoxLayout *logBtnLayout = new QHBoxLayout();
    m_btnClearLog = new QPushButton(QString::fromUtf8("清除日志"), this);
    m_btnClearLog->setToolTip(QString::fromUtf8("清除操作日志"));
    logBtnLayout->addWidget(m_btnClearLog);
    logBtnLayout->addStretch();
    logLayout->addLayout(logBtnLayout);
    
    mainLayout->addWidget(m_groupLog);
}

void NetworkMacWidget::connectSignals()
{
    // 配置方案
    connect(m_btnApplyProfile, &QPushButton::clicked, this, &NetworkMacWidget::onApplyProfile);
    connect(m_comboProfile, QOverload<int>::of(&QComboBox::currentIndexChanged), 
            this, &NetworkMacWidget::onProfileSelectionChanged);
    
    // 网卡相关
    connect(m_btnRefreshAdapters, &QPushButton::clicked, this, &NetworkMacWidget::onRefreshAdapters);
    connect(m_btnViewCurrentIP, &QPushButton::clicked, this, &NetworkMacWidget::onViewCurrentIP);
    
    // IP模式
    connect(m_comboIpMode, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &NetworkMacWidget::onIpModeChanged);
    
    // 操作按钮
    connect(m_btnApplyManual, &QPushButton::clicked, this, &NetworkMacWidget::onApplyManual);
    connect(m_btnSetDHCP, &QPushButton::clicked, this, &NetworkMacWidget::onSetDHCP);
    connect(m_btnRestoreMac, &QPushButton::clicked, this, &NetworkMacWidget::onRestoreMac);
    connect(m_btnEnableMacModify, &QPushButton::clicked, this, &NetworkMacWidget::onEnableMacModify);
    connect(m_btnSetMacOnly, &QPushButton::clicked, this, &NetworkMacWidget::onSetMacOnly);
    
    // 配置管理
    connect(m_btnSaveAsProfile, &QPushButton::clicked, this, &NetworkMacWidget::onSaveAsProfile);
    connect(m_btnUpdateProfile, &QPushButton::clicked, this, &NetworkMacWidget::onUpdateProfile);
    connect(m_btnDeleteProfile, &QPushButton::clicked, this, &NetworkMacWidget::onDeleteProfile);
    connect(m_btnReloadConfig, &QPushButton::clicked, this, &NetworkMacWidget::onReloadConfig);
    connect(m_btnOpenConfigFile, &QPushButton::clicked, this, &NetworkMacWidget::onOpenConfigFile);
    
    // 日志
    connect(m_btnClearLog, &QPushButton::clicked, this, &NetworkMacWidget::onClearLog);
    
    // Manager信号
    connect(m_manager, &NetworkMacManager::profileApplied, this, &NetworkMacWidget::onProfileApplied);
    connect(m_manager, &NetworkMacManager::operationLog, this, &NetworkMacWidget::onOperationLog);
    connect(m_manager, &NetworkMacManager::operationError, this, &NetworkMacWidget::onOperationError);
    connect(m_manager, &NetworkMacManager::systemAdaptersReady, this, &NetworkMacWidget::onSystemAdaptersReady);
}

void NetworkMacWidget::initialize()
{
    loadConfig();
    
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
        appendLog(QString::fromUtf8("⚠ 警告: 程序未以管理员身份运行，部分功能可能无法使用！"));
    }
#endif
}

void NetworkMacWidget::loadConfig()
{
    m_configFilePath = QCoreApplication::applicationDirPath() + "/network_config.json";
    
    if (QFile::exists(m_configFilePath)) {
        if (m_manager->loadConfig(m_configFilePath)) {
            appendLog(QString::fromUtf8("配置文件加载成功: %1").arg(m_configFilePath));
            updateProfileCombo();
            updateAdapterCombo();
        } else {
            appendErrorLog(QString::fromUtf8("配置文件加载失败"));
        }
    } else {
        // 配置文件不存在，创建默认配置
        appendLog(QString::fromUtf8("配置文件不存在，正在创建默认配置..."));
        if (m_manager->createDefaultConfig(m_configFilePath)) {
            // 创建成功后加载配置
            if (m_manager->loadConfig(m_configFilePath)) {
                appendLog(QString::fromUtf8("默认配置已加载"));
                updateProfileCombo();
                updateAdapterCombo();
            }
        } else {
            appendErrorLog(QString::fromUtf8("创建默认配置文件失败"));
        }
    }
}

void NetworkMacWidget::updateProfileCombo()
{
    m_comboProfile->clear();
    QList<NetworkProfile> profiles = m_manager->getProfiles();
    for (const NetworkProfile &profile : profiles) {
        m_comboProfile->addItem(profile.name, profile.id);
    }
}

void NetworkMacWidget::updateAdapterCombo()
{
    m_comboAdapter->clear();
    QList<NetworkAdapterInfo> adapters = m_manager->getAdapters();
    for (const NetworkAdapterInfo &adapter : adapters) {
        // 格式: [索引] 显示名称 (如 [0005] 有线网卡(Realtek))
        QString displayText;
        if (!adapter.registryIndex.isEmpty()) {
            displayText = QString("[%1] %2").arg(adapter.registryIndex, adapter.displayName);
        } else {
            displayText = adapter.displayName;
        }
        m_comboAdapter->addItem(displayText, adapter.id);
    }
}

void NetworkMacWidget::loadProfileDetails(const QString &profileId)
{
    NetworkProfile profile = m_manager->getProfileById(profileId);
    if (profile.id.isEmpty()) {
        clearProfileDetails();
        return;
    }
    
    m_labelProfileDesc->setText(profile.description);
    
    // 设置网卡选择
    int adapterIndex = m_comboAdapter->findData(profile.adapterId);
    if (adapterIndex >= 0) {
        m_comboAdapter->setCurrentIndex(adapterIndex);
    }
    
    // IP模式
    int ipModeIndex = m_comboIpMode->findData(profile.ipMode);
    if (ipModeIndex >= 0) {
        m_comboIpMode->setCurrentIndex(ipModeIndex);
    }
    
    // IP配置
    m_editIpAddress->setText(profile.ipAddress);
    m_editSubnetMask->setText(profile.subnetMask);
    m_editGateway->setText(profile.gateway);
    m_editDnsPrimary->setText(profile.dnsPrimary);
    m_editDnsSecondary->setText(profile.dnsSecondary);
    
    // MAC配置
    m_editMacAddress->setText(NetworkMacManager::displayMacAddress(profile.macAddress));
    m_checkChangeMac->setChecked(profile.changeMac);
    
    // 根据IP模式启用/禁用字段
    setIpFieldsEnabled(profile.ipMode == "static");
}

void NetworkMacWidget::clearProfileDetails()
{
    m_labelProfileDesc->clear();
    m_editIpAddress->clear();
    m_editSubnetMask->clear();
    m_editGateway->clear();
    m_editDnsPrimary->clear();
    m_editDnsSecondary->clear();
    m_editMacAddress->clear();
    m_checkChangeMac->setChecked(false);
}

void NetworkMacWidget::setIpFieldsEnabled(bool enabled)
{
    m_editIpAddress->setEnabled(enabled);
    m_editSubnetMask->setEnabled(enabled);
    m_editGateway->setEnabled(enabled);
    m_editDnsPrimary->setEnabled(enabled);
    m_editDnsSecondary->setEnabled(enabled);
}

QString NetworkMacWidget::getSelectedAdapterId()
{
    return m_comboAdapter->currentData().toString();
}

QString NetworkMacWidget::getSelectedProfileId()
{
    return m_comboProfile->currentData().toString();
}

void NetworkMacWidget::appendLog(const QString &message)
{
    QString timestamp = QDateTime::currentDateTime().toString("[hh:mm:ss] ");
    m_textLog->append(timestamp + message);
}

void NetworkMacWidget::appendErrorLog(const QString &error)
{
    QString timestamp = QDateTime::currentDateTime().toString("[hh:mm:ss] ");
    m_textLog->append(QString("<span style='color:red;'>%1⚠ %2</span>").arg(timestamp, error));
}

NetworkProfile NetworkMacWidget::collectCurrentProfile()
{
    NetworkProfile profile;
    profile.adapterId = getSelectedAdapterId();
    profile.ipMode = m_comboIpMode->currentData().toString();
    profile.ipAddress = m_editIpAddress->text().trimmed();
    profile.subnetMask = m_editSubnetMask->text().trimmed();
    profile.gateway = m_editGateway->text().trimmed();
    profile.dnsPrimary = m_editDnsPrimary->text().trimmed();
    profile.dnsSecondary = m_editDnsSecondary->text().trimmed();
    profile.macAddress = NetworkMacManager::formatMacAddress(m_editMacAddress->text().trimmed());
    profile.changeMac = m_checkChangeMac->isChecked();
    return profile;
}

// ==================== 槽函数实现 ====================

void NetworkMacWidget::onApplyProfile()
{
    QString profileId = getSelectedProfileId();
    if (profileId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择配置方案！"));
        return;
    }
    
    NetworkProfile profile = m_manager->getProfileById(profileId);
    
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认应用配置"),
        QString::fromUtf8("确定要应用配置方案「%1」吗？\n\n%2").arg(profile.name, profile.description),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        appendLog(QString::fromUtf8("正在应用配置: %1").arg(profile.name));
        m_manager->applyProfile(profileId);
    }
}

void NetworkMacWidget::onProfileSelectionChanged(int index)
{
    if (index < 0) {
        clearProfileDetails();
        return;
    }
    
    QString profileId = m_comboProfile->itemData(index).toString();
    loadProfileDetails(profileId);
}

void NetworkMacWidget::onRefreshAdapters()
{
    appendLog(QString::fromUtf8("正在刷新系统网卡列表..."));
    m_manager->refreshSystemAdapters();
}

void NetworkMacWidget::onViewCurrentIP()
{
#ifdef Q_OS_WIN
    QProcess process;
    process.start("ipconfig", QStringList() << "/all");
    process.waitForFinished(10000);
    
    QByteArray rawOutput = process.readAllStandardOutput();
    
    // Windows控制台默认是GBK编码(代码页936)
    QTextCodec *codec = QTextCodec::codecForName("GBK");
    QString output;
    if (codec) {
        output = codec->toUnicode(rawOutput);
    } else {
        output = QString::fromLocal8Bit(rawOutput);
    }
    
    // 创建可复制内容的弹框
    QDialog *dialog = new QDialog(this);
    dialog->setWindowTitle(QString::fromUtf8("当前网络配置"));
    dialog->resize(1000, 900);  // 更大的窗口
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    
    QVBoxLayout *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(10, 10, 10, 10);
    
    QTextEdit *textEdit = new QTextEdit(dialog);
    textEdit->setReadOnly(true);
    textEdit->setFont(QFont("Consolas", 10));
    textEdit->setPlainText(output);
    textEdit->setLineWrapMode(QTextEdit::NoWrap);  // 不换行，方便查看
    
    QPushButton *btnCopy = new QPushButton(QString::fromUtf8("复制全部"), dialog);
    QPushButton *btnClose = new QPushButton(QString::fromUtf8("关闭"), dialog);
    btnCopy->setFixedWidth(100);
    btnClose->setFixedWidth(100);
    
    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    btnLayout->addWidget(btnCopy);
    btnLayout->addWidget(btnClose);
    
    layout->addWidget(textEdit);
    layout->addLayout(btnLayout);
    
    connect(btnCopy, &QPushButton::clicked, [textEdit, this]() {
        QApplication::clipboard()->setText(textEdit->toPlainText());
        QMessageBox::information(const_cast<NetworkMacWidget*>(this), 
            QString::fromUtf8("提示"), QString::fromUtf8("已复制到剪贴板"));
    });
    connect(btnClose, &QPushButton::clicked, dialog, &QDialog::close);
    
    dialog->show();
    
    appendLog(QString::fromUtf8("已打开网络配置信息窗口"));
#endif
}

void NetworkMacWidget::onApplyManual()
{
    QString adapterId = getSelectedAdapterId();
    if (adapterId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择网卡！"));
        return;
    }
    
    NetworkAdapterInfo adapter = m_manager->getAdapterById(adapterId);
    if (adapter.id.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("未找到网卡配置！"));
        return;
    }
    
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认应用"),
        QString::fromUtf8("确定要手动应用当前配置吗？"),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply != QMessageBox::Yes) {
        return;
    }
    
    appendLog(QString::fromUtf8("开始手动应用配置..."));
    
    // 自动查找注册表索引和接口名称
    QString registryIndex = adapter.registryIndex;
    if (registryIndex.isEmpty() && !adapter.name.isEmpty()) {
        registryIndex = m_manager->findRegistryIndexByName(adapter.name);
    }
    
    QString interfaceName = adapter.interfaceName;
    if (interfaceName.isEmpty() && !adapter.name.isEmpty()) {
        interfaceName = m_manager->getInterfaceNameByAdapterName(adapter.name);
    }
    
    // 修改MAC
    if (m_checkChangeMac->isChecked()) {
        QString mac = NetworkMacManager::formatMacAddress(m_editMacAddress->text());
        if (!mac.isEmpty() && !registryIndex.isEmpty()) {
            appendLog(QString::fromUtf8("正在修改MAC地址: %1").arg(NetworkMacManager::displayMacAddress(mac)));
            m_manager->setMacAddress(registryIndex, mac);
        }
    }
    
    // 先刷新网卡使MAC生效（如果修改了MAC）
    if (m_checkChangeMac->isChecked() && !interfaceName.isEmpty()) {
        appendLog(QString::fromUtf8("刷新网卡使MAC生效..."));
        m_manager->refreshAdapter(interfaceName);
    }
    
    // 然后设置IP（在网卡启用后设置，确保配置生效）
    QString ipMode = m_comboIpMode->currentData().toString();
    if (!interfaceName.isEmpty()) {
        if (ipMode == "dhcp") {
            appendLog(QString::fromUtf8("正在设置DHCP..."));
            m_manager->setDHCP(interfaceName);
        } else {
            appendLog(QString::fromUtf8("正在设置静态IP..."));
            m_manager->setStaticIP(interfaceName,
                                   m_editIpAddress->text(),
                                   m_editSubnetMask->text(),
                                   m_editGateway->text(),
                                   m_editDnsPrimary->text(),
                                   m_editDnsSecondary->text());
        }
    }
    
    appendLog(QString::fromUtf8("手动配置应用完成"));
}

void NetworkMacWidget::onSetDHCP()
{
    QString adapterId = getSelectedAdapterId();
    if (adapterId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择网卡！"));
        return;
    }
    
    NetworkAdapterInfo adapter = m_manager->getAdapterById(adapterId);
    
    QString interfaceName = adapter.interfaceName;
    if (interfaceName.isEmpty() && !adapter.name.isEmpty()) {
        interfaceName = m_manager->getInterfaceNameByAdapterName(adapter.name);
    }
    
    if (interfaceName.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("错误"),
                            QString::fromUtf8("无法找到网络接口名称！"));
        return;
    }
    
    appendLog(QString::fromUtf8("正在设置DHCP: %1").arg(adapter.displayName));
    m_manager->setDHCP(interfaceName);
    
    m_comboIpMode->setCurrentIndex(m_comboIpMode->findData("dhcp"));
}

void NetworkMacWidget::onIpModeChanged(int index)
{
    QString mode = m_comboIpMode->itemData(index).toString();
    setIpFieldsEnabled(mode == "static");
}

void NetworkMacWidget::onRestoreMac()
{
    QString adapterId = getSelectedAdapterId();
    if (adapterId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择网卡！"));
        return;
    }
    
    NetworkAdapterInfo adapter = m_manager->getAdapterById(adapterId);
    
    QString registryIndex = adapter.registryIndex;
    if (registryIndex.isEmpty() && !adapter.name.isEmpty()) {
        registryIndex = m_manager->findRegistryIndexByName(adapter.name);
    }
    
    QString interfaceName = adapter.interfaceName;
    if (interfaceName.isEmpty() && !adapter.name.isEmpty()) {
        interfaceName = m_manager->getInterfaceNameByAdapterName(adapter.name);
    }
    
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认恢复MAC"),
        QString::fromUtf8("确定要恢复网卡「%1」的原始MAC地址吗？\n\n"
                          "这将删除注册表中的自定义MAC设置。").arg(adapter.displayName),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        appendLog(QString::fromUtf8("正在恢复原始MAC: %1").arg(adapter.displayName));
        m_manager->restoreOriginalMac(registryIndex);
        
        if (!interfaceName.isEmpty()) {
            appendLog(QString::fromUtf8("正在刷新网卡..."));
            m_manager->refreshAdapter(interfaceName);
        }
        
        appendLog(QString::fromUtf8("MAC地址已恢复"));
    }
}

void NetworkMacWidget::onEnableMacModify()
{
    QString adapterId = getSelectedAdapterId();
    if (adapterId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择网卡！"));
        return;
    }
    
    NetworkAdapterInfo adapter = m_manager->getAdapterById(adapterId);
    
    QString registryIndex = adapter.registryIndex;
    if (registryIndex.isEmpty() && !adapter.name.isEmpty()) {
        appendLog(QString::fromUtf8("正在查找网卡注册表索引..."));
        registryIndex = m_manager->findRegistryIndexByName(adapter.name);
    }
    
    if (registryIndex.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("错误"),
                            QString::fromUtf8("无法找到网卡的注册表索引！"));
        return;
    }
    
    if (m_manager->isMacModificationEnabled(registryIndex)) {
        QMessageBox::information(this, QString::fromUtf8("提示"),
                                QString::fromUtf8("该网卡已启用MAC地址修改功能！\n\n"
                                                  "如果在设备管理器中看不到「网络地址」选项，\n"
                                                  "请尝试禁用再启用网卡，或重启电脑。"));
        return;
    }
    
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("启用MAC修改功能"),
        QString::fromUtf8("某些网卡默认不支持修改MAC地址。\n\n"
                          "此操作将为网卡「%1」添加注册表项，\n"
                          "使其在设备管理器的高级选项中显示「网络地址」选项。\n\n"
                          "注册表索引: %2\n\n"
                          "确定要继续吗？").arg(adapter.displayName, registryIndex),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        appendLog(QString::fromUtf8("正在为网卡启用MAC修改功能: %1").arg(adapter.displayName));
        
        bool success = m_manager->enableMacAddressModification(registryIndex);
        
        if (success) {
            QMessageBox::information(this, QString::fromUtf8("成功"),
                                    QString::fromUtf8("MAC地址修改功能已启用！\n\n"
                                                      "请在设备管理器中禁用再启用网卡，\n"
                                                      "或重启电脑后生效。\n\n"
                                                      "之后可在网卡属性的「高级」选项卡中\n"
                                                      "找到「网络地址」选项来修改MAC。"));
        }
    }
}

void NetworkMacWidget::onSetMacOnly()
{
    QString adapterId = getSelectedAdapterId();
    if (adapterId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择网卡！"));
        return;
    }
    
    QString macAddress = m_editMacAddress->text().trimmed();
    if (macAddress.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请输入MAC地址！"));
        return;
    }
    
    QString formattedMac = NetworkMacManager::formatMacAddress(macAddress);
    if (!NetworkMacManager::isValidMacAddress(formattedMac)) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("MAC地址格式无效！\n\n请输入12位十六进制字符，如：\n00:1A:2B:3C:4D:5E 或 001A2B3C4D5E"));
        return;
    }
    
    NetworkAdapterInfo adapter = m_manager->getAdapterById(adapterId);
    QString adapterName = adapter.displayName.isEmpty() ? adapterId : adapter.displayName;
    
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认修改MAC"),
        QString::fromUtf8("确定要将网卡「%1」的MAC地址修改为：\n\n%2\n\n注意：修改后需要刷新网卡才能生效。")
            .arg(adapterName, NetworkMacManager::displayMacAddress(formattedMac)),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        appendLog(QString::fromUtf8("开始单独修改MAC地址..."));
        m_manager->setMacOnly(adapterId, formattedMac);
    }
}

void NetworkMacWidget::onSaveAsProfile()
{
    bool ok;
    QString name = QInputDialog::getText(this,
        QString::fromUtf8("保存新方案"),
        QString::fromUtf8("请输入新方案名称:"),
        QLineEdit::Normal, QString(), &ok);
    
    if (!ok || name.trimmed().isEmpty()) {
        return;
    }
    
    QString id = name.toLower().replace(' ', '_').replace(QRegularExpression("[^a-z0-9_]"), "");
    id = QString("custom_%1_%2").arg(id).arg(QDateTime::currentDateTime().toString("yyyyMMddHHmmss"));
    
    NetworkProfile profile = collectCurrentProfile();
    profile.id = id;
    profile.name = name;
    profile.description = QString::fromUtf8("自定义方案 - %1").arg(name);
    
    m_manager->addProfile(profile);
    m_manager->saveConfig(m_configFilePath);
    
    updateProfileCombo();
    
    int index = m_comboProfile->findData(id);
    if (index >= 0) {
        m_comboProfile->setCurrentIndex(index);
    }
    
    appendLog(QString::fromUtf8("新方案已保存: %1").arg(name));
}

void NetworkMacWidget::onUpdateProfile()
{
    QString profileId = getSelectedProfileId();
    if (profileId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择要更新的配置方案！"));
        return;
    }
    
    NetworkProfile oldProfile = m_manager->getProfileById(profileId);
    
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认更新"),
        QString::fromUtf8("确定要更新配置方案「%1」吗？").arg(oldProfile.name),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        NetworkProfile profile = collectCurrentProfile();
        profile.id = profileId;
        profile.name = oldProfile.name;
        profile.description = oldProfile.description;
        
        m_manager->updateProfile(profile);
        m_manager->saveConfig(m_configFilePath);
        
        appendLog(QString::fromUtf8("配置方案已更新: %1").arg(oldProfile.name));
    }
}

void NetworkMacWidget::onDeleteProfile()
{
    QString profileId = getSelectedProfileId();
    if (profileId.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("请先选择要删除的配置方案！"));
        return;
    }
    
    NetworkProfile profile = m_manager->getProfileById(profileId);
    
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        QString::fromUtf8("确认删除"),
        QString::fromUtf8("确定要删除配置方案「%1」吗？\n\n此操作不可恢复！").arg(profile.name),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        m_manager->removeProfile(profileId);
        m_manager->saveConfig(m_configFilePath);
        
        updateProfileCombo();
        appendLog(QString::fromUtf8("配置方案已删除: %1").arg(profile.name));
    }
}

void NetworkMacWidget::onReloadConfig()
{
    appendLog(QString::fromUtf8("正在重新加载配置文件..."));
    loadConfig();
}

void NetworkMacWidget::onOpenConfigFile()
{
    if (QFile::exists(m_configFilePath)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_configFilePath));
        appendLog(QString::fromUtf8("已打开配置文件"));
    } else {
        QMessageBox::warning(this, QString::fromUtf8("警告"),
                            QString::fromUtf8("配置文件不存在: %1").arg(m_configFilePath));
    }
}

void NetworkMacWidget::onClearLog()
{
    m_textLog->clear();
}

void NetworkMacWidget::onProfileApplied(const QString &profileId, bool success, const QString &message)
{
    Q_UNUSED(profileId);
    if (success) {
        appendLog(message);
    } else {
        appendErrorLog(message);
    }
}

void NetworkMacWidget::onOperationLog(const QString &message)
{
    appendLog(message);
}

void NetworkMacWidget::onOperationError(const QString &error)
{
    appendErrorLog(error);
}

void NetworkMacWidget::onSystemAdaptersReady(const QList<NetworkAdapterInfo> &adapters)
{
    appendLog(QString::fromUtf8("发现 %1 个系统网卡:").arg(adapters.size()));
    
    // 获取配置文件中已有的网卡列表
    QList<NetworkAdapterInfo> existingAdapters = m_manager->getAdapters();
    QSet<QString> existingNames;
    for (const NetworkAdapterInfo &existing : existingAdapters) {
        existingNames.insert(existing.name.toLower());
    }
    
    int addedCount = 0;
    for (const NetworkAdapterInfo &adapter : adapters) {
        // 格式: [索引] 网卡名称 MAC地址
        appendLog(QString::fromUtf8("  - [%1] %2  MAC: %3")
                  .arg(adapter.registryIndex, adapter.name, 
                       NetworkMacManager::displayMacAddress(adapter.currentMac)));
        
        // 检查是否与配置文件中的网卡重复（按名称检查，忽略大小写）
        bool isDuplicate = existingNames.contains(adapter.name.toLower());
        
        // 检查下拉框中是否已存在（按名称部分匹配）
        bool existsInCombo = false;
        for (int i = 0; i < m_comboAdapter->count(); ++i) {
            QString itemText = m_comboAdapter->itemText(i);
            if (itemText.contains(adapter.name, Qt::CaseInsensitive)) {
                existsInCombo = true;
                break;
            }
        }
        
        if (!isDuplicate && !existsInCombo) {
            // 格式: [索引] 网卡名称
            QString displayText = QString("[%1] %2").arg(adapter.registryIndex, adapter.name);
            m_comboAdapter->addItem(displayText, adapter.name);
            addedCount++;
        }
    }
    
    if (addedCount > 0) {
        appendLog(QString::fromUtf8("已添加 %1 个新网卡到列表").arg(addedCount));
    } else {
        appendLog(QString::fromUtf8("所有网卡已存在于配置中"));
    }
}
