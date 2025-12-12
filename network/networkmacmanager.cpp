#include "networkmacmanager.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QProcess>
#include <QRegularExpression>
#include <QDir>
#include <QDateTime>
#include <QStandardPaths>
#include <QThread>
#include <QTextCodec>
#include <QCoreApplication>
#include <QEventLoop>

#ifdef Q_OS_WIN
#include <windows.h>
#include <iphlpapi.h>
// 库链接已在.pro文件中通过 -liphlpapi 配置
#endif

NetworkMacManager::NetworkMacManager(QObject *parent)
    : QObject(parent)
    , m_registryBasePath("HKLM\\SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}")
{
}

NetworkMacManager::~NetworkMacManager()
{
}

bool NetworkMacManager::loadConfig(const QString &configPath)
{
    QFile file(configPath);
    if (!file.open(QIODevice::ReadOnly)) {
        emit operationError(QString::fromUtf8("无法打开配置文件: %1").arg(configPath));
        return false;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (doc.isNull()) {
        emit operationError(QString::fromUtf8("配置文件解析失败: %1").arg(error.errorString()));
        return false;
    }
    
    QJsonObject root = doc.object();
    
    // 解析注册表基础路径
    if (root.contains("registry_path")) {
        m_registryBasePath = root["registry_path"].toString();
    }
    
    // 解析网卡配置
    m_adapters.clear();
    QJsonArray adaptersArray = root["network_adapters"].toArray();
    for (const QJsonValue &val : adaptersArray) {
        QJsonObject obj = val.toObject();
        NetworkAdapterInfo adapter;
        adapter.id = obj["id"].toString();
        adapter.name = obj["name"].toString();
        adapter.displayName = obj["display_name"].toString();
        adapter.registryIndex = obj["registry_index"].toString();
        adapter.interfaceName = obj["interface_name"].toString();
        adapter.isEnabled = true;
        m_adapters.append(adapter);
    }
    
    // 解析配置方案
    m_profiles.clear();
    QJsonArray profilesArray = root["profiles"].toArray();
    for (const QJsonValue &val : profilesArray) {
        QJsonObject obj = val.toObject();
        NetworkProfile profile;
        profile.id = obj["id"].toString();
        profile.name = obj["name"].toString();
        profile.description = obj["description"].toString();
        profile.adapterId = obj["adapter_id"].toString();
        profile.ipMode = obj["ip_mode"].toString();
        profile.ipAddress = obj["ip_address"].toString();
        profile.subnetMask = obj["subnet_mask"].toString();
        profile.gateway = obj["gateway"].toString();
        profile.dnsPrimary = obj["dns_primary"].toString();
        profile.dnsSecondary = obj["dns_secondary"].toString();
        profile.macAddress = obj["mac_address"].toString();
        profile.changeMac = obj["change_mac"].toBool();
        m_profiles.append(profile);
    }
    
    m_configPath = configPath;
    emit operationLog(QString::fromUtf8("配置文件加载成功，共 %1 个网卡, %2 个配置方案")
                      .arg(m_adapters.size()).arg(m_profiles.size()));
    return true;
}

bool NetworkMacManager::saveConfig(const QString &configPath)
{
    QJsonObject root;
    root["version"] = "1.0";
    root["description"] = QString::fromUtf8("网络与MAC配置文件 - 可根据不同银行需求修改");
    root["registry_path"] = m_registryBasePath;
    
    // 保存网卡配置
    QJsonArray adaptersArray;
    for (const NetworkAdapterInfo &adapter : m_adapters) {
        QJsonObject obj;
        obj["id"] = adapter.id;
        obj["name"] = adapter.name;
        obj["display_name"] = adapter.displayName;
        obj["registry_index"] = adapter.registryIndex;
        obj["interface_name"] = adapter.interfaceName;
        adaptersArray.append(obj);
    }
    root["network_adapters"] = adaptersArray;
    
    // 保存配置方案
    QJsonArray profilesArray;
    for (const NetworkProfile &profile : m_profiles) {
        QJsonObject obj;
        obj["id"] = profile.id;
        obj["name"] = profile.name;
        obj["description"] = profile.description;
        obj["adapter_id"] = profile.adapterId;
        obj["ip_mode"] = profile.ipMode;
        obj["ip_address"] = profile.ipAddress;
        obj["subnet_mask"] = profile.subnetMask;
        obj["gateway"] = profile.gateway;
        obj["dns_primary"] = profile.dnsPrimary;
        obj["dns_secondary"] = profile.dnsSecondary;
        obj["mac_address"] = profile.macAddress;
        obj["change_mac"] = profile.changeMac;
        profilesArray.append(obj);
    }
    root["profiles"] = profilesArray;
    
    QJsonDocument doc(root);
    QString path = configPath.isEmpty() ? m_configPath : configPath;
    
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        emit operationError(QString::fromUtf8("无法写入配置文件: %1").arg(path));
        return false;
    }
    
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    
    emit operationLog(QString::fromUtf8("配置文件已保存"));
    return true;
}

QList<NetworkAdapterInfo> NetworkMacManager::getAdapters() const
{
    return m_adapters;
}

QList<NetworkProfile> NetworkMacManager::getProfiles() const
{
    return m_profiles;
}

NetworkAdapterInfo NetworkMacManager::getAdapterById(const QString &id) const
{
    for (const NetworkAdapterInfo &adapter : m_adapters) {
        if (adapter.id == id) {
            return adapter;
        }
    }
    return NetworkAdapterInfo();
}

NetworkProfile NetworkMacManager::getProfileById(const QString &id) const
{
    for (const NetworkProfile &profile : m_profiles) {
        if (profile.id == id) {
            return profile;
        }
    }
    return NetworkProfile();
}

void NetworkMacManager::refreshSystemAdapters()
{
    m_systemAdapters.clear();
    
#ifdef Q_OS_WIN
    // 使用 wmic 获取网卡信息
    QString output = executeCommand("wmic", QStringList() << "nic" << "get" << "name,index,macaddress" << "/format:csv");
    
    QStringList lines = output.split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.trimmed().isEmpty() || line.contains("Node,Index")) {
            continue;
        }
        
        QStringList parts = line.split(',');
        if (parts.size() >= 4) {
            NetworkAdapterInfo info;
            info.registryIndex = parts[1].trimmed();
            // 格式化为4位
            bool ok;
            int idx = info.registryIndex.toInt(&ok);
            if (ok) {
                info.registryIndex = QString("%1").arg(idx, 4, 10, QChar('0'));
            }
            info.currentMac = parts[2].trimmed().remove(':').remove('-');
            info.name = parts[3].trimmed();
            info.displayName = info.name;
            
            // 跳过虚拟网卡
            if (info.name.contains("Virtual", Qt::CaseInsensitive) ||
                info.name.contains("Bluetooth", Qt::CaseInsensitive) ||
                info.name.contains("WAN Miniport", Qt::CaseInsensitive)) {
                continue;
            }
            
            if (!info.name.isEmpty()) {
                m_systemAdapters.append(info);
            }
        }
    }
#endif
    
    emit systemAdaptersReady(m_systemAdapters);
}

QList<NetworkAdapterInfo> NetworkMacManager::getSystemAdapters() const
{
    return m_systemAdapters;
}

void NetworkMacManager::applyProfile(const QString &profileId)
{
    NetworkProfile profile = getProfileById(profileId);
    if (profile.id.isEmpty()) {
        emit profileApplied(profileId, false, QString::fromUtf8("未找到配置方案: %1").arg(profileId));
        return;
    }
    
    NetworkAdapterInfo adapter = getAdapterById(profile.adapterId);
    if (adapter.id.isEmpty()) {
        emit profileApplied(profileId, false, QString::fromUtf8("未找到网卡配置: %1").arg(profile.adapterId));
        return;
    }
    
    emit operationLog(QString::fromUtf8("开始应用配置: %1").arg(profile.name));
    
    // 自动查找注册表索引（如果配置文件中未指定或为空）
    QString registryIndex = adapter.registryIndex;
    if (registryIndex.isEmpty() && !adapter.name.isEmpty()) {
        emit operationLog(QString::fromUtf8("正在自动查找网卡 [%1] 的注册表索引...").arg(adapter.name));
        registryIndex = findRegistryIndexByName(adapter.name);
    }
    
    // 自动查找接口名称（如果配置文件中未指定或为空）
    QString interfaceName = adapter.interfaceName;
    if (interfaceName.isEmpty() && !adapter.name.isEmpty()) {
        emit operationLog(QString::fromUtf8("正在自动查找网卡 [%1] 的接口名称...").arg(adapter.name));
        interfaceName = getInterfaceNameByAdapterName(adapter.name);
        if (!interfaceName.isEmpty()) {
            emit operationLog(QString::fromUtf8("找到接口名称: %1").arg(interfaceName));
        }
    }
    
    bool success = true;
    QString message;
    
    // 1. 如果需要修改MAC地址
    if (profile.changeMac && !profile.macAddress.isEmpty()) {
        if (registryIndex.isEmpty()) {
            emit operationError(QString::fromUtf8("无法修改MAC：未找到网卡的注册表索引"));
            success = false;
        } else {
            emit operationLog(QString::fromUtf8("正在修改MAC地址为: %1").arg(displayMacAddress(profile.macAddress)));
            
            // 先备份注册表
            backupRegistryKey(registryIndex);
            
            // 设置MAC地址
            setMacAddress(registryIndex, profile.macAddress);
        }
    }
    
    // 2. 如果修改了MAC，需要先刷新网卡使MAC生效，然后再设置IP
    if (profile.changeMac && !profile.macAddress.isEmpty() && !registryIndex.isEmpty() && !interfaceName.isEmpty()) {
        emit operationLog(QString::fromUtf8("刷新网卡使MAC生效..."));
        refreshAdapter(interfaceName);
    }
    
    // 3. 设置IP（在网卡启用后设置，确保配置生效）
    if (interfaceName.isEmpty()) {
        emit operationError(QString::fromUtf8("无法设置IP：未找到网络接口名称"));
        success = false;
    } else if (profile.ipMode == "dhcp") {
        emit operationLog(QString::fromUtf8("正在设置DHCP自动获取IP..."));
        setDHCP(interfaceName);
    } else if (profile.ipMode == "static" && !profile.ipAddress.isEmpty()) {
        emit operationLog(QString::fromUtf8("正在设置静态IP: %1").arg(profile.ipAddress));
        setStaticIP(interfaceName, 
                    profile.ipAddress, 
                    profile.subnetMask, 
                    profile.gateway,
                    profile.dnsPrimary,
                    profile.dnsSecondary);
    }
    
    message = QString::fromUtf8("配置应用完成: %1").arg(profile.name);
    emit operationLog(message);
    emit profileApplied(profileId, success, message);
}

void NetworkMacManager::setStaticIP(const QString &interfaceName, 
                                     const QString &ip, 
                                     const QString &mask, 
                                     const QString &gateway,
                                     const QString &dns1,
                                     const QString &dns2)
{
#ifdef Q_OS_WIN
    // 合并所有命令为一个批处理，一次性执行（大幅提升速度）
    QStringList commands;
    
    // IP地址命令
    if (!gateway.isEmpty()) {
        commands << QString("netsh interface ipv4 set address \"%1\" static %2 %3 %4")
            .arg(interfaceName, ip, mask, gateway);
    } else {
        commands << QString("netsh interface ipv4 set address \"%1\" static %2 %3")
            .arg(interfaceName, ip, mask);
    }
    
    // DNS命令
    if (!dns1.isEmpty()) {
        commands << QString("netsh interface ipv4 set dnsservers \"%1\" static %2 primary")
            .arg(interfaceName, dns1);
    }
    if (!dns2.isEmpty()) {
        commands << QString("netsh interface ipv4 add dnsservers \"%1\" %2 index=2")
            .arg(interfaceName, dns2);
    }
    
    // 合并执行
    QString batchCmd = commands.join(" && ");
    QString output = executeCommand("cmd", QStringList() << "/c" << batchCmd);
    
    emit operationLog(QString::fromUtf8("设置IP: %1 / %2").arg(ip, mask));
    if (!dns1.isEmpty()) emit operationLog(QString::fromUtf8("设置DNS: %1, %2").arg(dns1, dns2));
    emit operationLog(QString::fromUtf8("结果: %1").arg(output.trimmed().isEmpty() ? QString::fromUtf8("成功") : output.trimmed()));
    
    emit ipChanged(interfaceName, true);
#endif
}

void NetworkMacManager::setDHCP(const QString &interfaceName)
{
#ifdef Q_OS_WIN
    emit operationLog(QString::fromUtf8("正在设置DHCP，接口名称: %1").arg(interfaceName));
    
    // 设置IP为DHCP
    QString cmdIP = QString("netsh interface ipv4 set address \"%1\" dhcp").arg(interfaceName);
    QString resultIP = executeCommand("cmd", QStringList() << "/c" << cmdIP);
    
    // 设置DNS为DHCP
    QString cmdDNS = QString("netsh interface ipv4 set dnsservers \"%1\" dhcp").arg(interfaceName);
    QString resultDNS = executeCommand("cmd", QStringList() << "/c" << cmdDNS);
    
    // 检查结果
    bool hasError = resultIP.contains("error", Qt::CaseInsensitive) || 
                    resultIP.contains("failed", Qt::CaseInsensitive) ||
                    resultIP.contains("找不到", Qt::CaseInsensitive) ||
                    resultIP.contains("无效", Qt::CaseInsensitive);
    
    if (hasError) {
        emit operationError(QString::fromUtf8("设置DHCP失败: %1").arg(resultIP.trimmed()));
    } else {
        // 检查是否包含成功标志（中文可能乱码，检查DHCP关键字）
        bool likelySuccess = resultIP.contains("DHCP", Qt::CaseInsensitive) || 
                             resultIP.trimmed().isEmpty();
        if (likelySuccess) {
            emit operationLog(QString::fromUtf8("✓ DHCP设置成功"));
        } else {
            emit operationLog(QString::fromUtf8("DHCP设置命令已执行，返回: %1").arg(resultIP.trimmed()));
        }
        emit operationLog(QString::fromUtf8("已设置为DHCP自动获取"));
    }
    
    emit ipChanged(interfaceName, !hasError);
#endif
}

void NetworkMacManager::setMacAddress(const QString &registryIndex, const QString &macAddress)
{
#ifdef Q_OS_WIN
    QString mac = formatMacAddress(macAddress);
    if (!isValidMacAddress(mac)) {
        emit operationError(QString::fromUtf8("无效的MAC地址: %1").arg(macAddress));
        return;
    }
    
    QString regPath = QString("%1\\%2").arg(m_registryBasePath, registryIndex);
    
    // 使用 reg add 命令添加 NetworkAddress
    QStringList args;
    args << "add" << regPath
         << "/v" << "NetworkAddress"
         << "/d" << mac
         << "/f";
    
    QString output = executeCommand("reg", args);
    
    emit operationLog(QString::fromUtf8("MAC地址已写入注册表: %1").arg(displayMacAddress(mac)));
    emit macChanged(registryIndex, mac, true);
#endif
}

QString NetworkMacManager::getCurrentMac(const QString &interfaceName)
{
    QString mac;
    
#ifdef Q_OS_WIN
    QStringList args;
    args << "/c" << QString("getmac /v | findstr \"%1\"").arg(interfaceName);
    QString output = executeCommand("cmd", args);
    
    // 解析MAC地址
    QRegularExpression rx("([0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}");
    QRegularExpressionMatch match = rx.match(output);
    if (match.hasMatch()) {
        mac = match.captured(0);
    }
#endif
    
    return mac;
}

void NetworkMacManager::restoreOriginalMac(const QString &registryIndex)
{
#ifdef Q_OS_WIN
    QString regPath = QString("%1\\%2").arg(m_registryBasePath, registryIndex);
    
    // 删除 NetworkAddress 注册表项以恢复原始MAC
    QStringList args;
    args << "delete" << regPath
         << "/v" << "NetworkAddress"
         << "/f";
    
    QString output = executeCommand("reg", args);
    emit operationLog(QString::fromUtf8("已删除自定义MAC地址，将恢复原始MAC"));
#endif
}

void NetworkMacManager::setAdapterEnabled(const QString &interfaceName, bool enabled)
{
#ifdef Q_OS_WIN
    // 使用 cmd /c 执行，确保中文接口名正确处理
    QString cmd = QString("netsh interface set interface \"%1\" admin=%2")
        .arg(interfaceName, enabled ? "enable" : "disable");
    
    QString output = executeCommand("cmd", QStringList() << "/c" << cmd);
    emit operationLog(QString::fromUtf8("%1网卡: %2").arg(enabled ? QString::fromUtf8("启用") : QString::fromUtf8("禁用"), interfaceName));
    
    if (!output.trimmed().isEmpty()) {
        emit operationLog(QString::fromUtf8("输出: %1").arg(output.trimmed()));
    }
#endif
}

void NetworkMacManager::refreshAdapter(const QString &interfaceName)
{
#ifdef Q_OS_WIN
    emit operationLog(QString::fromUtf8("刷新网卡: %1").arg(interfaceName));
    
    // 合并禁用和启用命令，中间用 timeout 等待
    QString batchCmd = QString("netsh interface set interface \"%1\" admin=disable && ping -n 2 127.0.0.1 >nul && netsh interface set interface \"%1\" admin=enable")
        .arg(interfaceName);
    
    QString output = executeCommand("cmd", QStringList() << "/c" << batchCmd);
    
    // 等待网卡完全启用
    QThread::msleep(1000);
    
    emit operationLog(QString::fromUtf8("网卡刷新完成"));
    emit adapterRefreshed(interfaceName);
#endif
}

void NetworkMacManager::addProfile(const NetworkProfile &profile)
{
    // 检查是否已存在
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (m_profiles[i].id == profile.id) {
            m_profiles[i] = profile;
            emit operationLog(QString::fromUtf8("已更新配置方案: %1").arg(profile.name));
            return;
        }
    }
    
    m_profiles.append(profile);
    emit operationLog(QString::fromUtf8("已添加配置方案: %1").arg(profile.name));
}

void NetworkMacManager::updateProfile(const NetworkProfile &profile)
{
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (m_profiles[i].id == profile.id) {
            m_profiles[i] = profile;
            emit operationLog(QString::fromUtf8("已更新配置方案: %1").arg(profile.name));
            return;
        }
    }
}

void NetworkMacManager::removeProfile(const QString &profileId)
{
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (m_profiles[i].id == profileId) {
            QString name = m_profiles[i].name;
            m_profiles.removeAt(i);
            emit operationLog(QString::fromUtf8("已删除配置方案: %1").arg(name));
            return;
        }
    }
}

void NetworkMacManager::addAdapter(const NetworkAdapterInfo &adapter)
{
    for (int i = 0; i < m_adapters.size(); ++i) {
        if (m_adapters[i].id == adapter.id) {
            m_adapters[i] = adapter;
            emit operationLog(QString::fromUtf8("已更新网卡配置: %1").arg(adapter.displayName));
            return;
        }
    }
    
    m_adapters.append(adapter);
    emit operationLog(QString::fromUtf8("已添加网卡配置: %1").arg(adapter.displayName));
}

void NetworkMacManager::updateAdapter(const NetworkAdapterInfo &adapter)
{
    for (int i = 0; i < m_adapters.size(); ++i) {
        if (m_adapters[i].id == adapter.id) {
            m_adapters[i] = adapter;
            emit operationLog(QString::fromUtf8("已更新网卡配置: %1").arg(adapter.displayName));
            return;
        }
    }
}

void NetworkMacManager::removeAdapter(const QString &adapterId)
{
    for (int i = 0; i < m_adapters.size(); ++i) {
        if (m_adapters[i].id == adapterId) {
            QString name = m_adapters[i].displayName;
            m_adapters.removeAt(i);
            emit operationLog(QString::fromUtf8("已删除网卡配置: %1").arg(name));
            return;
        }
    }
}

bool NetworkMacManager::isValidMacAddress(const QString &mac)
{
    QString cleaned = formatMacAddress(mac);
    if (cleaned.length() != 12) {
        return false;
    }
    
    QRegularExpression rx("^[0-9A-Fa-f]{12}$");
    return rx.match(cleaned).hasMatch();
}

QString NetworkMacManager::formatMacAddress(const QString &mac)
{
    return mac.toUpper().remove(':').remove('-').remove(' ');
}

QString NetworkMacManager::displayMacAddress(const QString &mac)
{
    QString cleaned = formatMacAddress(mac);
    if (cleaned.length() != 12) {
        return mac;
    }
    
    QStringList parts;
    for (int i = 0; i < 12; i += 2) {
        parts.append(cleaned.mid(i, 2));
    }
    return parts.join(':');
}

QString NetworkMacManager::executeCommand(const QString &command, const QStringList &args)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    
    if (args.isEmpty()) {
        process.start(command);
    } else {
        process.start(command, args);
    }
    
    // 使用非阻塞方式等待，避免"未响应"
    int waitCount = 0;
    while (!process.waitForFinished(100)) {
        // 每100ms处理一次事件，保持UI响应
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        
        // 超时检查（30秒）
        waitCount++;
        if (waitCount > 300) {  // 30秒超时
            process.kill();
            return QString::fromUtf8("命令执行超时");
        }
    }
    
    QByteArray rawOutput = process.readAllStandardOutput();
    
    // Windows 命令行输出通常是 GBK 编码
    QTextCodec *codec = QTextCodec::codecForName("GBK");
    if (codec) {
        return codec->toUnicode(rawOutput);
    }
    return QString::fromLocal8Bit(rawOutput);
}

bool NetworkMacManager::executeCommandAsync(const QString &command, const QStringList &args)
{
    QProcess *process = new QProcess(this);
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            process, &QProcess::deleteLater);
    
    if (args.isEmpty()) {
        process->start(command);
    } else {
        process->start(command, args);
    }
    
    return true;
}

bool NetworkMacManager::backupRegistryKey(const QString &registryIndex)
{
#ifdef Q_OS_WIN
    QString regPath = QString("%1\\%2").arg(m_registryBasePath, registryIndex);
    
    // 创建备份目录
    QString backupDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/backups";
    QDir().mkpath(backupDir);
    
    // 备份文件名
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString backupFile = QString("%1/reg_backup_%2_%3.reg").arg(backupDir, registryIndex, timestamp);
    
    // 导出注册表
    QStringList args;
    args << "export" << regPath << backupFile << "/y";
    
    QString output = executeCommand("reg", args);
    
    emit operationLog(QString::fromUtf8("注册表已备份到: %1").arg(backupFile));
    
    // 清理旧备份（保留最近10个）
    cleanupOldBackups(10);
    
    return true;
#else
    return false;
#endif
}

void NetworkMacManager::cleanupOldBackups(int keepCount)
{
    QString backupDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/backups";
    QDir dir(backupDir);
    
    if (!dir.exists()) {
        return;
    }
    
    // 获取所有备份文件，按时间排序（最新的在前）
    QStringList filters;
    filters << "reg_backup_*.reg";
    QFileInfoList files = dir.entryInfoList(filters, QDir::Files, QDir::Time);
    
    // 删除超过 keepCount 个的旧备份
    for (int i = keepCount; i < files.size(); ++i) {
        if (QFile::remove(files[i].absoluteFilePath())) {
            emit operationLog(QString::fromUtf8("已清理旧备份: %1").arg(files[i].fileName()));
        }
    }
}

QString NetworkMacManager::findRegistryIndexByName(const QString &adapterName)
{
#ifdef Q_OS_WIN
    // 方法1: 通过 wmic 查询网卡的 PNPDeviceID 或 Index
    // wmic nic where "name like '%Realtek%'" get index
    QString output = executeCommand("wmic", QStringList() 
        << "nic" << "get" << "name,index" << "/format:csv");
    
    QStringList lines = output.split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.contains(adapterName, Qt::CaseInsensitive)) {
            QStringList parts = line.split(',');
            if (parts.size() >= 2) {
                bool ok;
                int idx = parts[1].trimmed().toInt(&ok);
                if (ok) {
                    QString regIndex = QString("%1").arg(idx, 4, 10, QChar('0'));
                    emit operationLog(QString::fromUtf8("找到网卡 [%1] 的注册表索引: %2").arg(adapterName, regIndex));
                    return regIndex;
                }
            }
        }
    }
    
    // 方法2: 直接遍历注册表查找（更可靠）
    for (int i = 0; i < 100; ++i) {
        QString regIndex = QString("%1").arg(i, 4, 10, QChar('0'));
        QString regPath = QString("%1\\%2").arg(m_registryBasePath, regIndex);
        
        // 查询 DriverDesc 值
        QStringList args;
        args << "query" << regPath << "/v" << "DriverDesc";
        QString result = executeCommand("reg", args);
        
        if (result.contains(adapterName, Qt::CaseInsensitive)) {
            emit operationLog(QString::fromUtf8("找到网卡 [%1] 的注册表索引: %2").arg(adapterName, regIndex));
            return regIndex;
        }
    }
    
    emit operationError(QString::fromUtf8("未找到网卡 [%1] 的注册表索引").arg(adapterName));
    return QString();
#else
    return QString();
#endif
}

QString NetworkMacManager::getInterfaceNameByAdapterName(const QString &adapterName)
{
#ifdef Q_OS_WIN
    // 方法1: 快速匹配 - 根据网卡类型使用常见名称（最快）
    if (adapterName.contains("Wi-Fi", Qt::CaseInsensitive) || 
        adapterName.contains("Wireless", Qt::CaseInsensitive) ||
        adapterName.contains("WLAN", Qt::CaseInsensitive)) {
        emit operationLog(QString::fromUtf8("使用默认接口名称: WLAN"));
        return "WLAN";
    }
    if (adapterName.contains("Ethernet", Qt::CaseInsensitive) ||
        adapterName.contains("Realtek", Qt::CaseInsensitive) ||
        adapterName.contains("Intel", Qt::CaseInsensitive) ||
        adapterName.contains("GbE", Qt::CaseInsensitive) ||
        adapterName.contains("PCIe", Qt::CaseInsensitive)) {
        emit operationLog(QString::fromUtf8("使用默认接口名称: 以太网"));
        return QString::fromUtf8("以太网");
    }
    
    // 方法2: 使用 wmic 查询（备用）
    QString wmicOutput = executeCommand("wmic", QStringList()
        << "nic" << "where" << QString("name like '%%%1%%'").arg(adapterName)
        << "get" << "netconnectionid" << "/format:csv");
    
    QStringList lines = wmicOutput.split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.trimmed().isEmpty() || line.contains("NetConnectionID")) {
            continue;
        }
        QStringList parts = line.split(',');
        if (parts.size() >= 2) {
            QString ifName = parts[1].trimmed();
            if (!ifName.isEmpty() && !ifName.contains(QChar(0xFFFD))) {
                emit operationLog(QString::fromUtf8("找到接口名称: %1").arg(ifName));
                return ifName;
            }
        }
    }
    
    // 默认返回以太网
    return QString::fromUtf8("以太网");
#else
    return QString();
#endif
}

bool NetworkMacManager::enableMacAddressModification(const QString &registryIndex)
{
#ifdef Q_OS_WIN
    // 注册表路径: HKLM\SYSTEM\CurrentControlSet\Control\Class\{4d36e972-...}\xxxx\NDI\params\NetworkAddress
    QString ndiParamsPath = QString("%1\\%2\\NDI\\params\\NetworkAddress")
        .arg(m_registryBasePath, registryIndex);
    
    emit operationLog(QString::fromUtf8("正在为网卡启用MAC地址修改功能..."));
    emit operationLog(QString::fromUtf8("注册表路径: %1").arg(ndiParamsPath));
    
    // 先创建注册表键
    QStringList createKeyArgs;
    createKeyArgs << "add" << ndiParamsPath << "/f";
    executeCommand("reg", createKeyArgs);
    
    // 添加 ParamDesc = "网络地址"
    QStringList args1;
    args1 << "add" << ndiParamsPath << "/v" << "ParamDesc" << "/d" << QString::fromUtf8("网络地址") << "/f";
    executeCommand("reg", args1);
    
    // 添加 Type = "edit"
    QStringList args2;
    args2 << "add" << ndiParamsPath << "/v" << "Type" << "/d" << "edit" << "/f";
    executeCommand("reg", args2);
    
    // 添加 Default = ""
    QStringList args3;
    args3 << "add" << ndiParamsPath << "/v" << "Default" << "/d" << "" << "/f";
    executeCommand("reg", args3);
    
    // 添加 LimitText = "12"
    QStringList args4;
    args4 << "add" << ndiParamsPath << "/v" << "LimitText" << "/d" << "12" << "/f";
    executeCommand("reg", args4);
    
    // 添加 UpperCase = "1"
    QStringList args5;
    args5 << "add" << ndiParamsPath << "/v" << "UpperCase" << "/d" << "1" << "/f";
    executeCommand("reg", args5);
    
    // 添加 Optional = "1"
    QStringList args6;
    args6 << "add" << ndiParamsPath << "/v" << "Optional" << "/d" << "1" << "/f";
    executeCommand("reg", args6);
    
    emit operationLog(QString::fromUtf8("MAC地址修改功能已启用！需要在设备管理器中禁用再启用网卡，或重启电脑后生效。"));
    return true;
#else
    return false;
#endif
}

bool NetworkMacManager::isMacModificationEnabled(const QString &registryIndex)
{
#ifdef Q_OS_WIN
    QString ndiParamsPath = QString("%1\\%2\\NDI\\params\\NetworkAddress")
        .arg(m_registryBasePath, registryIndex);
    
    // 查询注册表键是否存在
    QStringList args;
    args << "query" << ndiParamsPath << "/v" << "ParamDesc";
    QString result = executeCommand("reg", args);
    
    // 如果包含 "ParamDesc" 则表示已启用
    return result.contains("ParamDesc", Qt::CaseInsensitive) && 
           !result.contains("ERROR", Qt::CaseInsensitive);
#else
    return false;
#endif
}

bool NetworkMacManager::createDefaultConfig(const QString &configPath)
{
    QJsonObject root;
    root["version"] = "1.1";
    root["description"] = QString::fromUtf8("网络与MAC配置文件 - 可根据不同银行需求修改。registry_index和interface_name可留空，程序会自动根据name查找");
    root["registry_path"] = m_registryBasePath;
    
    // 创建默认网卡配置
    QJsonArray adaptersArray;
    
    QJsonObject realtekAdapter;
    realtekAdapter["id"] = "realtek_eth";
    realtekAdapter["name"] = "Realtek PCIe GbE Family Controller";
    realtekAdapter["display_name"] = QString::fromUtf8("有线网卡(Realtek)");
    realtekAdapter["registry_index"] = "";
    realtekAdapter["interface_name"] = "";
    adaptersArray.append(realtekAdapter);
    
    QJsonObject mediatekAdapter;
    mediatekAdapter["id"] = "mediatek_wifi";
    mediatekAdapter["name"] = "MediaTek Wi-Fi 6E MT7922 160MHz Wireless LAN Card";
    mediatekAdapter["display_name"] = QString::fromUtf8("无线网卡(MediaTek)");
    mediatekAdapter["registry_index"] = "";
    mediatekAdapter["interface_name"] = "";
    adaptersArray.append(mediatekAdapter);
    
    root["network_adapters"] = adaptersArray;
    
    // 创建默认配置方案（与network_config.json完全一致）
    QJsonArray profilesArray;
    
    // 广发银行
    QJsonObject cgbProfile;
    cgbProfile["id"] = "cgb";
    cgbProfile["name"] = QString::fromUtf8("广发银行");
    cgbProfile["description"] = QString::fromUtf8("广发银行网络配置");
    cgbProfile["adapter_id"] = "realtek_eth";
    cgbProfile["ip_mode"] = "static";
    cgbProfile["ip_address"] = "22.96.1.247";
    cgbProfile["subnet_mask"] = "255.255.255.0";
    cgbProfile["gateway"] = "22.96.1.1";
    cgbProfile["dns_primary"] = "10.2.4.15";
    cgbProfile["dns_secondary"] = "10.2.4.16";
    cgbProfile["mac_address"] = "00E26914D135";
    cgbProfile["change_mac"] = true;
    profilesArray.append(cgbProfile);
    
    // 工商银行
    QJsonObject icbcProfile;
    icbcProfile["id"] = "icbc";
    icbcProfile["name"] = QString::fromUtf8("工商银行");
    icbcProfile["description"] = QString::fromUtf8("工商银行网络配置");
    icbcProfile["adapter_id"] = "realtek_eth";
    icbcProfile["ip_mode"] = "static";
    icbcProfile["ip_address"] = "115.4.93.215";
    icbcProfile["subnet_mask"] = "255.255.255.0";
    icbcProfile["gateway"] = "115.4.93.254";
    icbcProfile["dns_primary"] = "83.32.145.2";
    icbcProfile["dns_secondary"] = "83.32.241.1";
    icbcProfile["mac_address"] = "9880BB10E09D";
    icbcProfile["change_mac"] = true;
    profilesArray.append(icbcProfile);
    
    // 农信-散云柜D302
    QJsonObject gdnxD302Profile;
    gdnxD302Profile["id"] = "gdnx_d302";
    gdnxD302Profile["name"] = QString::fromUtf8("农信-散云柜D302");
    gdnxD302Profile["description"] = QString::fromUtf8("农信散云柜D302设备");
    gdnxD302Profile["adapter_id"] = "realtek_eth";
    gdnxD302Profile["ip_mode"] = "dhcp";
    gdnxD302Profile["ip_address"] = "";
    gdnxD302Profile["subnet_mask"] = "";
    gdnxD302Profile["gateway"] = "";
    gdnxD302Profile["dns_primary"] = "";
    gdnxD302Profile["dns_secondary"] = "";
    gdnxD302Profile["mac_address"] = "48210B2B6F36";
    gdnxD302Profile["change_mac"] = true;
    profilesArray.append(gdnxD302Profile);
    
    // 农信-超柜D274
    QJsonObject gdnxD274Profile;
    gdnxD274Profile["id"] = "gdnx_d274";
    gdnxD274Profile["name"] = QString::fromUtf8("农信-超柜D274");
    gdnxD274Profile["description"] = QString::fromUtf8("农信超柜D274设备");
    gdnxD274Profile["adapter_id"] = "realtek_eth";
    gdnxD274Profile["ip_mode"] = "dhcp";
    gdnxD274Profile["ip_address"] = "";
    gdnxD274Profile["subnet_mask"] = "";
    gdnxD274Profile["gateway"] = "";
    gdnxD274Profile["dns_primary"] = "";
    gdnxD274Profile["dns_secondary"] = "";
    gdnxD274Profile["mac_address"] = "000732310350";
    gdnxD274Profile["change_mac"] = true;
    profilesArray.append(gdnxD274Profile);
    
    // 农信-散云柜D259
    QJsonObject gdnxD259Profile;
    gdnxD259Profile["id"] = "gdnx_d259";
    gdnxD259Profile["name"] = QString::fromUtf8("农信-散云柜D259");
    gdnxD259Profile["description"] = QString::fromUtf8("农信散云柜D259设备");
    gdnxD259Profile["adapter_id"] = "realtek_eth";
    gdnxD259Profile["ip_mode"] = "dhcp";
    gdnxD259Profile["ip_address"] = "";
    gdnxD259Profile["subnet_mask"] = "";
    gdnxD259Profile["gateway"] = "";
    gdnxD259Profile["dns_primary"] = "";
    gdnxD259Profile["dns_secondary"] = "";
    gdnxD259Profile["mac_address"] = "00E046A42B63";
    gdnxD259Profile["change_mac"] = true;
    profilesArray.append(gdnxD259Profile);
    
    // 农信-恒银D284
    QJsonObject gdnxD284Profile;
    gdnxD284Profile["id"] = "gdnx_d284";
    gdnxD284Profile["name"] = QString::fromUtf8("农信-恒银D284");
    gdnxD284Profile["description"] = QString::fromUtf8("农信恒银D284设备");
    gdnxD284Profile["adapter_id"] = "realtek_eth";
    gdnxD284Profile["ip_mode"] = "dhcp";
    gdnxD284Profile["ip_address"] = "";
    gdnxD284Profile["subnet_mask"] = "";
    gdnxD284Profile["gateway"] = "";
    gdnxD284Profile["dns_primary"] = "";
    gdnxD284Profile["dns_secondary"] = "";
    gdnxD284Profile["mac_address"] = "00E046A306B3";
    gdnxD284Profile["change_mac"] = true;
    profilesArray.append(gdnxD284Profile);
    
    // 打印机IP-179
    QJsonObject printer179Profile;
    printer179Profile["id"] = "printer_179";
    printer179Profile["name"] = QString::fromUtf8("打印机IP-179");
    printer179Profile["description"] = QString::fromUtf8("连接打印机配置 179.254.1.166");
    printer179Profile["adapter_id"] = "realtek_eth";
    printer179Profile["ip_mode"] = "static";
    printer179Profile["ip_address"] = "179.254.1.166";
    printer179Profile["subnet_mask"] = "255.255.255.0";
    printer179Profile["gateway"] = "";
    printer179Profile["dns_primary"] = "";
    printer179Profile["dns_secondary"] = "";
    printer179Profile["mac_address"] = "";
    printer179Profile["change_mac"] = false;
    profilesArray.append(printer179Profile);
    
    // 打印机IP-189
    QJsonObject printer189Profile;
    printer189Profile["id"] = "printer_189";
    printer189Profile["name"] = QString::fromUtf8("打印机IP-189");
    printer189Profile["description"] = QString::fromUtf8("连接打印机配置 189.254.1.166");
    printer189Profile["adapter_id"] = "realtek_eth";
    printer189Profile["ip_mode"] = "static";
    printer189Profile["ip_address"] = "189.254.1.166";
    printer189Profile["subnet_mask"] = "255.255.255.0";
    printer189Profile["gateway"] = "";
    printer189Profile["dns_primary"] = "";
    printer189Profile["dns_secondary"] = "";
    printer189Profile["mac_address"] = "";
    printer189Profile["change_mac"] = false;
    profilesArray.append(printer189Profile);
    
    // 打印机IP-169
    QJsonObject printer169Profile;
    printer169Profile["id"] = "printer_169";
    printer169Profile["name"] = QString::fromUtf8("打印机IP-169");
    printer169Profile["description"] = QString::fromUtf8("连接打印机配置 169.254.1.166");
    printer169Profile["adapter_id"] = "realtek_eth";
    printer169Profile["ip_mode"] = "static";
    printer169Profile["ip_address"] = "169.254.1.166";
    printer169Profile["subnet_mask"] = "255.255.255.0";
    printer169Profile["gateway"] = "";
    printer169Profile["dns_primary"] = "";
    printer169Profile["dns_secondary"] = "";
    printer169Profile["mac_address"] = "";
    printer169Profile["change_mac"] = false;
    profilesArray.append(printer169Profile);
    
    // DHCP自动获取
    QJsonObject dhcpProfile;
    dhcpProfile["id"] = "dhcp_auto";
    dhcpProfile["name"] = QString::fromUtf8("自动获取IP(DHCP)");
    dhcpProfile["description"] = QString::fromUtf8("自动获取IP地址");
    dhcpProfile["adapter_id"] = "realtek_eth";
    dhcpProfile["ip_mode"] = "dhcp";
    dhcpProfile["ip_address"] = "";
    dhcpProfile["subnet_mask"] = "";
    dhcpProfile["gateway"] = "";
    dhcpProfile["dns_primary"] = "";
    dhcpProfile["dns_secondary"] = "";
    dhcpProfile["mac_address"] = "";
    dhcpProfile["change_mac"] = false;
    profilesArray.append(dhcpProfile);
    
    root["profiles"] = profilesArray;
    
    // 写入文件
    QJsonDocument doc(root);
    QFile file(configPath);
    if (!file.open(QIODevice::WriteOnly)) {
        emit operationError(QString::fromUtf8("无法创建配置文件: %1").arg(configPath));
        return false;
    }
    
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    
    emit operationLog(QString::fromUtf8("已创建默认配置文件: %1").arg(configPath));
    return true;
}

void NetworkMacManager::setMacOnly(const QString &adapterId, const QString &macAddress)
{
    NetworkAdapterInfo adapter = getAdapterById(adapterId);
    if (adapter.id.isEmpty()) {
        emit operationError(QString::fromUtf8("未找到网卡: %1").arg(adapterId));
        return;
    }
    
    // 查找注册表索引
    QString registryIndex = adapter.registryIndex;
    if (registryIndex.isEmpty() && !adapter.name.isEmpty()) {
        emit operationLog(QString::fromUtf8("正在查找网卡 [%1] 的注册表索引...").arg(adapter.name));
        registryIndex = findRegistryIndexByName(adapter.name);
    }
    
    if (registryIndex.isEmpty()) {
        emit operationError(QString::fromUtf8("无法找到网卡的注册表索引"));
        return;
    }
    
    // 查找接口名称（用于刷新网卡）
    QString interfaceName = adapter.interfaceName;
    if (interfaceName.isEmpty() && !adapter.name.isEmpty()) {
        interfaceName = getInterfaceNameByAdapterName(adapter.name);
    }
    
    // 备份注册表
    backupRegistryKey(registryIndex);
    
    // 设置MAC地址
    emit operationLog(QString::fromUtf8("正在修改MAC地址为: %1").arg(displayMacAddress(macAddress)));
    setMacAddress(registryIndex, macAddress);
    
    // 刷新网卡使MAC生效
    if (!interfaceName.isEmpty()) {
        emit operationLog(QString::fromUtf8("正在刷新网卡使MAC生效..."));
        refreshAdapter(interfaceName);
    }
    
    emit operationLog(QString::fromUtf8("MAC地址修改完成"));
}
