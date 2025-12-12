#ifndef IPQUERYMANAGER_H
#define IPQUERYMANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QString>
#include <QMap>

// IP 信息结构体
struct IPInfo {
    QString ip;
    QString country;
    QString region;
    QString city;
    QString isp;
    QString asn;
    QString timezone;
    double lat = 0;
    double lon = 0;
    int risk = -1;
    QString riskLevel;
    QString usageType;
    bool isProxy = false;
    bool isHosting = false;
    int totalReports = 0;
    QString source;  // 数据来源
};

// 数据源枚举
enum class DataSource {
    Ping0cc = 0,      // ping0.cc (推荐)
    ProxyCheck = 1,   // ProxyCheck.io
    AbuseIPDB = 2,    // AbuseIPDB
    IPAPI = 3,        // IP-API
    MultiSource = 4   // 多源聚合
};

class IPQueryManager : public QObject
{
    Q_OBJECT

public:
    explicit IPQueryManager(QObject *parent = nullptr);
    ~IPQueryManager();

    // 设置 API Key
    void setAbuseIPDBKey(const QString &key);
    QString getAbuseIPDBKey() const;

    // 查询本机 IP
    void queryMyIP(DataSource source);
    
    // 查询指定 IP
    void queryIP(const QString &ip, DataSource source);
    
    // 获取本机局域网 IP 列表
    static QString getLocalIPAddresses();

signals:
    // IP 信息查询完成
    void ipInfoReady(const IPInfo &info);
    
    // 风控值查询完成
    void riskInfoReady(const IPInfo &info);
    
    // 查询出错
    void queryError(const QString &error);
    
    // 状态更新
    void statusUpdate(const QString &status);

private slots:
    // ping0.cc 响应
    void onPing0ccReply(QNetworkReply *reply);
    
    // 获取 IP 响应 (用于 ProxyCheck.io 等需要先获取 IP 的数据源)
    void onGetIPReply(QNetworkReply *reply);
    
    // ProxyCheck.io 响应
    void onProxyCheckReply(QNetworkReply *reply);
    
    // AbuseIPDB 响应
    void onAbuseIPDBReply(QNetworkReply *reply);
    
    // IP-API 响应
    void onIPAPIReply(QNetworkReply *reply);
    
    // 多源聚合响应
    void onMultiSourceReply(QNetworkReply *reply);

private:
    // 解析 ping0.cc 响应
    IPInfo parsePing0ccResponse(const QString &response);
    
    // 解析 ProxyCheck.io 响应
    IPInfo parseProxyCheckResponse(const QJsonObject &obj, const QString &ip);
    
    // 解析 AbuseIPDB 响应
    IPInfo parseAbuseIPDBResponse(const QJsonObject &obj);
    
    // 解析 IP-API 响应
    IPInfo parseIPAPIResponse(const QJsonObject &obj);
    
    // 根据风控值获取风险等级文本
    QString getRiskLevelText(int risk);
    
    // 国家名称翻译 (英文转中文)
    QString translateCountry(const QString &englishName);

private:
    QNetworkAccessManager *m_networkManager;
    QNetworkAccessManager *m_riskManager;
    QNetworkAccessManager *m_multiSourceManager;
    
    QString m_abuseIPDBKey;
    QString m_currentIP;
    DataSource m_currentSource;
    
    // 多源聚合相关
    int m_multiSourcePendingCount;
    int m_multiSourceTotalRisk;
    int m_multiSourceValidCount;
    QMap<QString, int> m_multiSourceResults;
    
    // 国家名称翻译映射表
    static QMap<QString, QString> s_countryTranslation;
    static void initCountryTranslation();
};

#endif // IPQUERYMANAGER_H
