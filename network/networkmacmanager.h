#ifndef NETWORKMACMANAGER_H
#define NETWORKMACMANAGER_H

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>

// 网络适配器信息
struct NetworkAdapterInfo {
    QString id;              // 配置文件中的ID
    QString name;            // 网卡驱动名称
    QString displayName;     // 显示名称
    QString registryIndex;   // 注册表索引 (如 0005)
    QString interfaceName;   // 接口名称 (如 以太网, WLAN)
    QString currentMac;      // 当前MAC地址
    QString currentIp;       // 当前IP地址
    bool isEnabled;          // 是否启用
};

// 网络配置方案
struct NetworkProfile {
    QString id;              // 方案ID
    QString name;            // 方案名称
    QString description;     // 描述
    QString adapterId;       // 关联的网卡ID
    QString ipMode;          // ip模式: static/dhcp
    QString ipAddress;       // IP地址
    QString subnetMask;      // 子网掩码
    QString gateway;         // 网关
    QString dnsPrimary;      // 首选DNS
    QString dnsSecondary;    // 备用DNS
    QString macAddress;      // MAC地址
    bool changeMac;          // 是否修改MAC
};

class NetworkMacManager : public QObject
{
    Q_OBJECT

public:
    explicit NetworkMacManager(QObject *parent = nullptr);
    ~NetworkMacManager();

    // 加载配置文件
    bool loadConfig(const QString &configPath);
    bool saveConfig(const QString &configPath);
    
    // 获取网卡和方案列表
    QList<NetworkAdapterInfo> getAdapters() const;
    QList<NetworkProfile> getProfiles() const;
    NetworkAdapterInfo getAdapterById(const QString &id) const;
    NetworkProfile getProfileById(const QString &id) const;
    
    // 获取系统网卡信息
    void refreshSystemAdapters();
    QList<NetworkAdapterInfo> getSystemAdapters() const;
    
    // 应用网络配置
    void applyProfile(const QString &profileId);
    
    // 单独设置IP
    void setStaticIP(const QString &interfaceName, 
                     const QString &ip, 
                     const QString &mask, 
                     const QString &gateway,
                     const QString &dns1 = QString(),
                     const QString &dns2 = QString());
    void setDHCP(const QString &interfaceName);
    
    // 单独设置MAC地址
    void setMacAddress(const QString &registryIndex, const QString &macAddress);
    
    // 获取当前MAC地址
    QString getCurrentMac(const QString &interfaceName);
    
    // 恢复原始MAC地址
    void restoreOriginalMac(const QString &registryIndex);
    
    // 禁用/启用网卡
    void setAdapterEnabled(const QString &interfaceName, bool enabled);
    
    // 刷新网卡状态（禁用再启用使MAC生效）
    void refreshAdapter(const QString &interfaceName);
    
    // 添加/修改/删除配置方案
    void addProfile(const NetworkProfile &profile);
    void updateProfile(const NetworkProfile &profile);
    void removeProfile(const QString &profileId);
    
    // 添加/修改网卡配置
    void addAdapter(const NetworkAdapterInfo &adapter);
    void updateAdapter(const NetworkAdapterInfo &adapter);
    void removeAdapter(const QString &adapterId);
    
    // 验证MAC地址格式
    static bool isValidMacAddress(const QString &mac);
    static QString formatMacAddress(const QString &mac);  // 去掉冒号和横杠
    static QString displayMacAddress(const QString &mac); // 添加冒号显示
    
    // 自动查找网卡的注册表索引（通过网卡名称）
    QString findRegistryIndexByName(const QString &adapterName);
    
    // 获取网卡的接口名称（如"以太网"、"WLAN"）
    QString getInterfaceNameByAdapterName(const QString &adapterName);
    
    // 启用网卡的MAC地址修改功能（添加NDI\params\NetworkAddress注册表项）
    bool enableMacAddressModification(const QString &registryIndex);
    
    // 检查网卡是否已启用MAC地址修改功能
    bool isMacModificationEnabled(const QString &registryIndex);
    
    // 创建默认配置文件
    bool createDefaultConfig(const QString &configPath);
    
    // 单独修改MAC地址（不需要Profile）
    void setMacOnly(const QString &adapterId, const QString &macAddress);

signals:
    void profileApplied(const QString &profileId, bool success, const QString &message);
    void macChanged(const QString &adapterId, const QString &newMac, bool success);
    void ipChanged(const QString &interfaceName, bool success);
    void adapterRefreshed(const QString &interfaceName);
    void operationLog(const QString &message);
    void operationError(const QString &error);
    void systemAdaptersReady(const QList<NetworkAdapterInfo> &adapters);

private:
    QList<NetworkAdapterInfo> m_adapters;
    QList<NetworkProfile> m_profiles;
    QList<NetworkAdapterInfo> m_systemAdapters;
    QString m_registryBasePath;
    QString m_configPath;
    
    // 执行命令并获取输出
    QString executeCommand(const QString &command, const QStringList &args = QStringList());
    bool executeCommandAsync(const QString &command, const QStringList &args = QStringList());
    
    // 备份注册表（安全措施）
    bool backupRegistryKey(const QString &registryIndex);
    
    // 清理旧备份文件（保留最近N个）
    void cleanupOldBackups(int keepCount = 10);
};

#endif // NETWORKMACMANAGER_H
