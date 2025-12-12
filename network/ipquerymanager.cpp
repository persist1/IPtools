#include "ipquerymanager.h"
#include <QNetworkRequest>
#include <QNetworkInterface>
#include <QHostAddress>
#include <QRegularExpression>

// 静态成员初始化
QMap<QString, QString> IPQueryManager::s_countryTranslation;

IPQueryManager::IPQueryManager(QObject *parent)
    : QObject(parent)
    , m_networkManager(new QNetworkAccessManager(this))
    , m_riskManager(new QNetworkAccessManager(this))
    , m_multiSourceManager(new QNetworkAccessManager(this))
    , m_multiSourcePendingCount(0)
    , m_multiSourceTotalRisk(0)
    , m_multiSourceValidCount(0)
{
    initCountryTranslation();
}

IPQueryManager::~IPQueryManager()
{
}

void IPQueryManager::initCountryTranslation()
{
    if (!s_countryTranslation.isEmpty()) return;
    
    // 常用国家名称翻译
    s_countryTranslation["China"] = QString::fromUtf8("中国");
    s_countryTranslation["Japan"] = QString::fromUtf8("日本");
    s_countryTranslation["South Korea"] = QString::fromUtf8("韩国");
    s_countryTranslation["United States"] = QString::fromUtf8("美国");
    s_countryTranslation["United Kingdom"] = QString::fromUtf8("英国");
    s_countryTranslation["Germany"] = QString::fromUtf8("德国");
    s_countryTranslation["France"] = QString::fromUtf8("法国");
    s_countryTranslation["Russia"] = QString::fromUtf8("俄罗斯");
    s_countryTranslation["Canada"] = QString::fromUtf8("加拿大");
    s_countryTranslation["Australia"] = QString::fromUtf8("澳大利亚");
    s_countryTranslation["India"] = QString::fromUtf8("印度");
    s_countryTranslation["Brazil"] = QString::fromUtf8("巴西");
    s_countryTranslation["Singapore"] = QString::fromUtf8("新加坡");
    s_countryTranslation["Hong Kong"] = QString::fromUtf8("香港");
    s_countryTranslation["Taiwan"] = QString::fromUtf8("台湾");
    s_countryTranslation["Thailand"] = QString::fromUtf8("泰国");
    s_countryTranslation["Vietnam"] = QString::fromUtf8("越南");
    s_countryTranslation["Malaysia"] = QString::fromUtf8("马来西亚");
    s_countryTranslation["Indonesia"] = QString::fromUtf8("印度尼西亚");
    s_countryTranslation["Philippines"] = QString::fromUtf8("菲律宾");
    s_countryTranslation["Netherlands"] = QString::fromUtf8("荷兰");
    s_countryTranslation["Italy"] = QString::fromUtf8("意大利");
    s_countryTranslation["Spain"] = QString::fromUtf8("西班牙");
    s_countryTranslation["Sweden"] = QString::fromUtf8("瑞典");
    s_countryTranslation["Switzerland"] = QString::fromUtf8("瑞士");
    s_countryTranslation["Norway"] = QString::fromUtf8("挪威");
    s_countryTranslation["Finland"] = QString::fromUtf8("芬兰");
    s_countryTranslation["Denmark"] = QString::fromUtf8("丹麦");
    s_countryTranslation["Poland"] = QString::fromUtf8("波兰");
    s_countryTranslation["Turkey"] = QString::fromUtf8("土耳其");
    s_countryTranslation["Mexico"] = QString::fromUtf8("墨西哥");
    s_countryTranslation["Argentina"] = QString::fromUtf8("阿根廷");
    s_countryTranslation["South Africa"] = QString::fromUtf8("南非");
    s_countryTranslation["Egypt"] = QString::fromUtf8("埃及");
    s_countryTranslation["Israel"] = QString::fromUtf8("以色列");
    s_countryTranslation["UAE"] = QString::fromUtf8("阿联酋");
    s_countryTranslation["Saudi Arabia"] = QString::fromUtf8("沙特阿拉伯");
    s_countryTranslation["New Zealand"] = QString::fromUtf8("新西兰");
    s_countryTranslation["Ireland"] = QString::fromUtf8("爱尔兰");
    s_countryTranslation["Austria"] = QString::fromUtf8("奥地利");
    s_countryTranslation["Belgium"] = QString::fromUtf8("比利时");
    s_countryTranslation["Czech Republic"] = QString::fromUtf8("捷克");
    s_countryTranslation["Greece"] = QString::fromUtf8("希腊");
    s_countryTranslation["Portugal"] = QString::fromUtf8("葡萄牙");
    s_countryTranslation["Ukraine"] = QString::fromUtf8("乌克兰");
    s_countryTranslation["Romania"] = QString::fromUtf8("罗马尼亚");
    s_countryTranslation["Hungary"] = QString::fromUtf8("匈牙利");
}

QString IPQueryManager::translateCountry(const QString &englishName)
{
    if (s_countryTranslation.contains(englishName)) {
        return s_countryTranslation[englishName];
    }
    return englishName;  // 没有翻译则返回原文
}

void IPQueryManager::setAbuseIPDBKey(const QString &key)
{
    m_abuseIPDBKey = key;
}

QString IPQueryManager::getAbuseIPDBKey() const
{
    return m_abuseIPDBKey;
}

QString IPQueryManager::getLocalIPAddresses()
{
    QString result;
    QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    int index = 1;
    
    for (const QNetworkInterface &interface : interfaces) {
        if (interface.flags().testFlag(QNetworkInterface::IsUp) &&
            interface.flags().testFlag(QNetworkInterface::IsRunning) &&
            !interface.flags().testFlag(QNetworkInterface::IsLoopBack)) {
            
            QList<QNetworkAddressEntry> entries = interface.addressEntries();
            for (const QNetworkAddressEntry &entry : entries) {
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol) {
                    result += QString::fromUtf8("🖥 网卡 %1: %2\n").arg(index).arg(interface.humanReadableName());
                    result += QString::fromUtf8("    IP地址:    %1\n").arg(entry.ip().toString());
                    result += QString::fromUtf8("    子网掩码:  %1\n").arg(entry.netmask().toString());
                    result += QString::fromUtf8("    MAC地址:   %1\n").arg(interface.hardwareAddress());
                    index++;
                }
            }
        }
    }
    
    if (result.isEmpty()) {
        result = QString::fromUtf8("未找到活动的网络接口");
    }
    
    return result;
}

void IPQueryManager::queryMyIP(DataSource source)
{
    m_currentSource = source;
    emit statusUpdate(QString::fromUtf8("正在获取本机公网IP..."));
    
    QNetworkRequest request;
    
    switch (source) {
        case DataSource::Ping0cc:
        case DataSource::MultiSource:
            // ping0.cc 直接返回 IP 和地理信息
            request.setUrl(QUrl("http://ipv4.ping0.cc/geo"));
            connect(m_networkManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onPing0ccReply, Qt::UniqueConnection);
            break;
            
        case DataSource::ProxyCheck:
            // ProxyCheck.io 需要先获取 IP，使用 HTTP 的 ip-api 只获取 IP
            request.setUrl(QUrl("http://ip-api.com/json/?fields=query"));
            connect(m_networkManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onGetIPReply, Qt::UniqueConnection);
            break;
            
        case DataSource::AbuseIPDB:
            // AbuseIPDB 需要先获取 IP (使用 HTTP)
            request.setUrl(QUrl("http://ip-api.com/json/?fields=query"));
            connect(m_networkManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onGetIPReply, Qt::UniqueConnection);
            break;
            
        case DataSource::IPAPI:
            // IP-API 直接返回 IP 和地理信息 (带中文)
            request.setUrl(QUrl("http://ip-api.com/json/?lang=zh-CN&fields=status,message,country,regionName,city,isp,org,as,proxy,hosting,query,lat,lon,timezone"));
            connect(m_networkManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onIPAPIReply, Qt::UniqueConnection);
            break;
    }
    
    m_networkManager->get(request);
}

void IPQueryManager::queryIP(const QString &ip, DataSource source)
{
    m_currentIP = ip;
    m_currentSource = source;
    
    QNetworkRequest request;
    
    switch (source) {
        case DataSource::Ping0cc:
            // ping0.cc 无法查询指定 IP，使用 ProxyCheck.io 代替
        case DataSource::ProxyCheck:
        {
            QString url = QString("http://proxycheck.io/v3/%1?vpn=1&asn=1&risk=1").arg(ip);
            request.setUrl(QUrl(url));
            connect(m_riskManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onProxyCheckReply, Qt::UniqueConnection);
            m_riskManager->get(request);
            return;
        }
        
        case DataSource::AbuseIPDB:
        {
            if (m_abuseIPDBKey.isEmpty()) {
                emit queryError(QString::fromUtf8("请先配置 AbuseIPDB API Key"));
                return;
            }
            QString url = QString("https://api.abuseipdb.com/api/v2/check?ipAddress=%1&maxAgeInDays=90&verbose").arg(ip);
            request.setUrl(QUrl(url));
            request.setRawHeader("Key", m_abuseIPDBKey.toUtf8());
            request.setRawHeader("Accept", "application/json");
            connect(m_riskManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onAbuseIPDBReply, Qt::UniqueConnection);
            m_riskManager->get(request);
            return;
        }
        
        case DataSource::IPAPI:
        {
            QString url = QString("http://ip-api.com/json/%1?lang=zh-CN&fields=status,message,country,regionName,city,isp,org,as,proxy,hosting,query,lat,lon,timezone").arg(ip);
            request.setUrl(QUrl(url));
            connect(m_riskManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onIPAPIReply, Qt::UniqueConnection);
            m_riskManager->get(request);
            return;
        }
        
        case DataSource::MultiSource:
        {
            // 多源聚合查询
            m_multiSourcePendingCount = 0;
            m_multiSourceTotalRisk = 0;
            m_multiSourceValidCount = 0;
            m_multiSourceResults.clear();
            
            // 1. ProxyCheck.io
            {
                QString url = QString("http://proxycheck.io/v3/%1?vpn=1&asn=1&risk=1").arg(ip);
                QNetworkRequest req;
                req.setUrl(QUrl(url));
                req.setAttribute(QNetworkRequest::User, "proxycheck");
                m_multiSourceManager->get(req);
                m_multiSourcePendingCount++;
            }
            
            // 2. IP-API
            {
                QString url = QString("http://ip-api.com/json/%1?fields=status,proxy,hosting,query").arg(ip);
                QNetworkRequest req;
                req.setUrl(QUrl(url));
                req.setAttribute(QNetworkRequest::User, "ipapi");
                m_multiSourceManager->get(req);
                m_multiSourcePendingCount++;
            }
            
            // 3. AbuseIPDB (如果有 API Key)
            if (!m_abuseIPDBKey.isEmpty()) {
                QString url = QString("https://api.abuseipdb.com/api/v2/check?ipAddress=%1&maxAgeInDays=90").arg(ip);
                QNetworkRequest req;
                req.setUrl(QUrl(url));
                req.setRawHeader("Key", m_abuseIPDBKey.toUtf8());
                req.setRawHeader("Accept", "application/json");
                req.setAttribute(QNetworkRequest::User, "abuseipdb");
                m_multiSourceManager->get(req);
                m_multiSourcePendingCount++;
            }
            
            connect(m_multiSourceManager, &QNetworkAccessManager::finished,
                    this, &IPQueryManager::onMultiSourceReply, Qt::UniqueConnection);
            return;
        }
    }
}

void IPQueryManager::onPing0ccReply(QNetworkReply *reply)
{
    disconnect(m_networkManager, &QNetworkAccessManager::finished,
               this, &IPQueryManager::onPing0ccReply);
    
    if (reply->error() == QNetworkReply::NoError) {
        QString response = QString::fromUtf8(reply->readAll());
        IPInfo info = parsePing0ccResponse(response);
        info.source = "ping0.cc";
        
        if (!info.ip.isEmpty()) {
            m_currentIP = info.ip;
            emit ipInfoReady(info);
            
            // 保存当前数据源（多源聚合或ping0.cc）
            DataSource savedSource = m_currentSource;
            
            // 查询风控值 (使用 ProxyCheck.io)
            emit statusUpdate(QString::fromUtf8("正在查询风控值..."));
            
            if (savedSource == DataSource::MultiSource) {
                // 多源聚合：直接查询多个数据源的风控值
                queryIP(info.ip, DataSource::MultiSource);
            } else {
                // ping0.cc：只查询 ProxyCheck.io 风控值
                queryIP(info.ip, DataSource::Ping0cc);
            }
        } else {
            emit queryError(QString::fromUtf8("解析 ping0.cc 响应失败"));
        }
    } else {
        emit queryError(QString::fromUtf8("网络错误: %1").arg(reply->errorString()));
    }
    
    reply->deleteLater();
}

void IPQueryManager::onGetIPReply(QNetworkReply *reply)
{
    disconnect(m_networkManager, &QNetworkAccessManager::finished,
               this, &IPQueryManager::onGetIPReply);
    
    if (reply->error() == QNetworkReply::NoError) {
        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        QJsonObject obj = doc.object();
        
        // ip-api.com 返回 {"query": "..."}, ipify 返回 {"ip": "..."}
        QString ip = obj["query"].toString();
        if (ip.isEmpty()) {
            ip = obj["ip"].toString();
        }
        
        if (!ip.isEmpty()) {
            m_currentIP = ip;
            
            // 继续查询详细信息
            emit statusUpdate(QString::fromUtf8("正在获取详细信息..."));
            queryIP(ip, m_currentSource);
        } else {
            emit queryError(QString::fromUtf8("获取IP地址失败"));
        }
    } else {
        emit queryError(QString::fromUtf8("网络错误: %1").arg(reply->errorString()));
    }
    
    reply->deleteLater();
}

void IPQueryManager::onProxyCheckReply(QNetworkReply *reply)
{
    disconnect(m_riskManager, &QNetworkAccessManager::finished,
               this, &IPQueryManager::onProxyCheckReply);
    
    if (reply->error() == QNetworkReply::NoError) {
        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        QJsonObject obj = doc.object();
        
        IPInfo info = parseProxyCheckResponse(obj, m_currentIP);
        info.source = "ProxyCheck.io";
        
        // 只有直接选择 ProxyCheck.io 数据源时才显示 IP 信息
        // ping0.cc 和多源聚合的 IP 信息已经在 onPing0ccReply 中显示过了
        if (m_currentSource == DataSource::ProxyCheck) {
            emit ipInfoReady(info);
        }
        
        // 只有非多源聚合时才发出风控信息（多源聚合在 onMultiSourceReply 中处理）
        if (m_currentSource != DataSource::MultiSource) {
            emit riskInfoReady(info);
        }
    } else {
        emit queryError(QString::fromUtf8("ProxyCheck.io 错误: %1").arg(reply->errorString()));
    }
    
    reply->deleteLater();
}

void IPQueryManager::onAbuseIPDBReply(QNetworkReply *reply)
{
    disconnect(m_riskManager, &QNetworkAccessManager::finished,
               this, &IPQueryManager::onAbuseIPDBReply);
    
    if (reply->error() == QNetworkReply::NoError) {
        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        QJsonObject obj = doc.object();
        
        IPInfo info = parseAbuseIPDBResponse(obj);
        info.source = "AbuseIPDB";
        
        emit ipInfoReady(info);
        emit riskInfoReady(info);
    } else {
        QString errorStr = reply->errorString();
        emit queryError(QString::fromUtf8("AbuseIPDB 错误: %1").arg(errorStr));
        
        // TLS 错误提示
        if (errorStr.contains("TLS") || errorStr.contains("SSL")) {
            emit statusUpdate(QString::fromUtf8("💡 Qt 5.14.2 需要 OpenSSL 1.1.1 版本（不是 3.x）"));
        }
    }
    
    reply->deleteLater();
}

void IPQueryManager::onIPAPIReply(QNetworkReply *reply)
{
    disconnect(m_riskManager, &QNetworkAccessManager::finished,
               this, &IPQueryManager::onIPAPIReply);
    disconnect(m_networkManager, &QNetworkAccessManager::finished,
               this, &IPQueryManager::onIPAPIReply);
    
    if (reply->error() == QNetworkReply::NoError) {
        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        QJsonObject obj = doc.object();
        
        if (obj["status"].toString() == "success") {
            IPInfo info = parseIPAPIResponse(obj);
            info.source = "IP-API";
            
            emit ipInfoReady(info);
            emit riskInfoReady(info);
        } else {
            emit queryError(QString::fromUtf8("IP-API 查询失败"));
        }
    } else {
        emit queryError(QString::fromUtf8("IP-API 错误: %1").arg(reply->errorString()));
    }
    
    reply->deleteLater();
}

void IPQueryManager::onMultiSourceReply(QNetworkReply *reply)
{
    QString source = reply->request().attribute(QNetworkRequest::User).toString();
    
    if (reply->error() == QNetworkReply::NoError) {
        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        QJsonObject obj = doc.object();
        
        int risk = -1;
        
        if (source == "proxycheck") {
            // 解析 ProxyCheck.io v3
            QStringList keys = obj.keys();
            for (const QString &key : keys) {
                if (key != "status" && key != "query_time" && obj[key].isObject()) {
                    QJsonObject ipObj = obj[key].toObject();
                    // v3 格式: detections.risk
                    if (ipObj.contains("detections")) {
                        QJsonObject detectionsObj = ipObj["detections"].toObject();
                        if (detectionsObj.contains("risk")) {
                            QJsonValue val = detectionsObj.value("risk");
                            risk = val.isString() ? val.toString().toInt() : val.toInt();
                        }
                    }
                    // 兼容 v2 格式
                    else if (ipObj.contains("risk")) {
                        QJsonValue val = ipObj.value("risk");
                        risk = val.isString() ? val.toString().toInt() : val.toInt();
                    }
                    break;
                }
            }
        } else if (source == "ipapi") {
            if (obj["status"].toString() == "success") {
                bool isProxy = obj["proxy"].toBool();
                bool isHosting = obj["hosting"].toBool();
                if (isProxy && isHosting) risk = 85;
                else if (isProxy) risk = 70;
                else if (isHosting) risk = 40;
                else risk = 5;
            }
        } else if (source == "abuseipdb") {
            if (obj.contains("data")) {
                risk = obj["data"].toObject()["abuseConfidenceScore"].toInt();
            }
        }
        
        if (risk >= 0) {
            m_multiSourceResults[source] = risk;
            m_multiSourceTotalRisk += risk;
            m_multiSourceValidCount++;
        }
    }
    
    m_multiSourcePendingCount--;
    
    if (m_multiSourcePendingCount <= 0) {
        disconnect(m_multiSourceManager, &QNetworkAccessManager::finished,
                   this, &IPQueryManager::onMultiSourceReply);
        
        IPInfo info;
        info.ip = m_currentIP;
        info.source = QString::fromUtf8("多源聚合");
        
        if (m_multiSourceValidCount > 0) {
            info.risk = m_multiSourceTotalRisk / m_multiSourceValidCount;
            info.riskLevel = getRiskLevelText(info.risk);
        }
        
        emit riskInfoReady(info);
    }
    
    reply->deleteLater();
}

IPInfo IPQueryManager::parsePing0ccResponse(const QString &response)
{
    IPInfo info;
    
    QStringList lines = response.split('\n', QString::SkipEmptyParts);
    
    // 第1行: IP地址
    if (lines.size() >= 1) {
        info.ip = lines[0].trimmed();
        info.ip = info.ip.remove(QRegularExpression("\\x1b\\[[0-9;]*m"));
    }
    
    // 第2行: 地理位置信息
    if (lines.size() >= 2) {
        QString location = lines[1].trimmed();
        location = location.remove(QRegularExpression("\\x1b\\[[0-9;]*m"));
        
        if (location.contains(" - ")) {
            // 国外格式: "日本 东京 东京 - 亚马逊云 Aws"
            QStringList mainParts = location.split(" - ");
            if (mainParts.size() >= 1) {
                QStringList locParts = mainParts[0].split(QRegExp("\\s+"), QString::SkipEmptyParts);
                if (locParts.size() >= 1) info.country = locParts[0];
                if (locParts.size() >= 2) info.region = locParts[1];
                if (locParts.size() >= 3) info.city = locParts[2];
            }
        } else {
            // 中国格式: "中国  湖南省邵阳市大祥中国电信"
            QStringList parts = location.split(QRegExp("\\s+"), QString::SkipEmptyParts);
            if (parts.size() >= 1) {
                info.country = parts[0];
            }
            if (parts.size() >= 2) {
                QString detail = parts[1];
                int provinceEnd = detail.indexOf(QString::fromUtf8("省"));
                if (provinceEnd > 0) {
                    info.region = detail.left(provinceEnd + 1);
                    detail = detail.mid(provinceEnd + 1);
                }
                int cityEnd = detail.indexOf(QString::fromUtf8("市"));
                if (cityEnd > 0) {
                    info.city = detail.left(cityEnd + 1);
                } else {
                    info.city = detail;
                }
            }
        }
    }
    
    // 第4行: ISP
    if (lines.size() >= 4) {
        info.isp = lines[3].trimmed();
        info.isp = info.isp.remove(QRegularExpression("\\x1b\\[[0-9;]*m"));
    }
    
    info.timezone = "Asia/Shanghai";
    
    return info;
}

IPInfo IPQueryManager::parseProxyCheckResponse(const QJsonObject &obj, const QString &ip)
{
    IPInfo info;
    info.ip = ip;
    
    QStringList keys = obj.keys();
    for (const QString &key : keys) {
        if (key != "status" && key != "query_time" && obj[key].isObject()) {
            QJsonObject ipObj = obj[key].toObject();
            
            // v3 格式: 嵌套在 network/location/detections 对象中
            if (ipObj.contains("network")) {
                QJsonObject networkObj = ipObj["network"].toObject();
                info.asn = networkObj.value("asn").toString();
                info.isp = networkObj.value("provider").toString();
                info.usageType = networkObj.value("type").toString();  // Hosting, ISP 等
            }
            
            if (ipObj.contains("location")) {
                QJsonObject locationObj = ipObj["location"].toObject();
                info.country = translateCountry(locationObj.value("country_name").toString());
                info.region = locationObj.value("region_name").toString();
                info.city = locationObj.value("city_name").toString();
                info.timezone = locationObj.value("timezone").toString();
                info.lat = locationObj.value("latitude").toDouble();
                info.lon = locationObj.value("longitude").toDouble();
            }
            
            if (ipObj.contains("detections")) {
                QJsonObject detectionsObj = ipObj["detections"].toObject();
                QJsonValue riskVal = detectionsObj.value("risk");
                info.risk = riskVal.isString() ? riskVal.toString().toInt() : riskVal.toInt();
                info.isProxy = detectionsObj.value("proxy").toBool();
                info.isHosting = detectionsObj.value("hosting").toBool();
            }
            
            // 兼容 v2 格式 (直接在 ipObj 下)
            if (info.risk == -1) {
                if (ipObj.contains("risk")) {
                    QJsonValue val = ipObj.value("risk");
                    info.risk = val.isString() ? val.toString().toInt() : val.toInt();
                }
                if (info.country.isEmpty()) info.country = translateCountry(ipObj.value("country").toString());
                if (info.region.isEmpty()) info.region = ipObj.value("region").toString();
                if (info.city.isEmpty()) info.city = ipObj.value("city").toString();
                if (info.isp.isEmpty()) info.isp = ipObj.value("provider").toString();
                if (info.asn.isEmpty()) info.asn = ipObj.value("asn").toString();
            }
            
            info.riskLevel = getRiskLevelText(info.risk);
            break;
        }
    }
    
    return info;
}

IPInfo IPQueryManager::parseAbuseIPDBResponse(const QJsonObject &obj)
{
    IPInfo info;
    
    if (obj.contains("data")) {
        QJsonObject dataObj = obj["data"].toObject();
        
        info.ip = dataObj["ipAddress"].toString();
        info.country = translateCountry(dataObj["countryName"].toString());
        info.isp = dataObj["isp"].toString();
        info.usageType = dataObj["usageType"].toString();
        info.risk = dataObj["abuseConfidenceScore"].toInt();
        info.totalReports = dataObj["totalReports"].toInt();
        info.riskLevel = getRiskLevelText(info.risk);
    }
    
    return info;
}

IPInfo IPQueryManager::parseIPAPIResponse(const QJsonObject &obj)
{
    IPInfo info;
    
    info.ip = obj["query"].toString();
    info.country = obj["country"].toString();  // IP-API 带 lang=zh-CN 已经返回中文
    info.region = obj["regionName"].toString();
    info.city = obj["city"].toString();
    info.isp = obj["isp"].toString();
    info.asn = obj["as"].toString();
    info.timezone = obj["timezone"].toString();
    info.lat = obj["lat"].toDouble();
    info.lon = obj["lon"].toDouble();
    info.isProxy = obj["proxy"].toBool();
    info.isHosting = obj["hosting"].toBool();
    
    // 根据代理/托管状态计算风险值
    if (info.isProxy && info.isHosting) {
        info.risk = 85;
        info.riskLevel = QString::fromUtf8("代理/VPN + 数据中心IP");
    } else if (info.isProxy) {
        info.risk = 70;
        info.riskLevel = QString::fromUtf8("代理/VPN IP");
    } else if (info.isHosting) {
        info.risk = 40;
        info.riskLevel = QString::fromUtf8("数据中心/托管IP");
    } else {
        info.risk = 5;
        info.riskLevel = QString::fromUtf8("普通住宅IP");
    }
    
    return info;
}

QString IPQueryManager::getRiskLevelText(int risk)
{
    if (risk < 0) return QString::fromUtf8("未知");
    if (risk <= 15) return QString::fromUtf8("极度纯净IP");
    if (risk <= 25) return QString::fromUtf8("纯净IP");
    if (risk <= 33) return QString::fromUtf8("一般IP");
    if (risk <= 50) return QString::fromUtf8("微风险IP");
    if (risk <= 66) return QString::fromUtf8("中风险IP");
    if (risk <= 80) return QString::fromUtf8("高风险IP");
    return QString::fromUtf8("极度风险IP");
}
