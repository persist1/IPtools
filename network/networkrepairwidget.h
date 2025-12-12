#ifndef NETWORKREPAIRWIDGET_H
#define NETWORKREPAIRWIDGET_H

#include <QWidget>
#include <QGroupBox>
#include <QPushButton>
#include <QTextEdit>
#include <QComboBox>
#include <QLabel>
#include <QCheckBox>

/**
 * @brief 网络修复模块Widget
 * 
 * 提供常用的网络修复功能，包括：
 * - DNS缓存刷新
 * - IP释放/重获
 * - Winsock重置
 * - TCP/IP重置
 * - ARP缓存清除
 * - NetBIOS缓存清除
 * - 路由表清除
 * - 网卡重启
 */
class NetworkRepairWidget : public QWidget
{
    Q_OBJECT

public:
    explicit NetworkRepairWidget(QWidget *parent = nullptr);
    ~NetworkRepairWidget();

private slots:
    // 网络修复功能
    void onFlushDns();
    void onReleaseIP();
    void onRenewIP();
    void onResetWinsock();
    void onResetTcpIp();
    void onClearArp();
    void onClearNetBios();
    void onClearRoute();
    void onResetAdapter();
    void onFullRepair();
    void onClearLog();
    
    // 网络诊断
    void onPingTest();
    void onTraceroute();
    void onNslookup();
    void onNetstat();

private:
    void setupUI();
    void connectSignals();
    void appendLog(const QString &message);
    void appendErrorLog(const QString &error);
    void appendSuccessLog(const QString &message);
    bool executeCommand(const QString &command, const QString &description, bool showOutput = true);
    void refreshAdapterList();
    
    // UI组件 - 快速修复
    QGroupBox *m_groupQuickRepair;
    QPushButton *m_btnFlushDns;
    QPushButton *m_btnReleaseIP;
    QPushButton *m_btnRenewIP;
    QPushButton *m_btnClearArp;
    QPushButton *m_btnClearNetBios;
    
    // UI组件 - 高级修复
    QGroupBox *m_groupAdvancedRepair;
    QPushButton *m_btnResetWinsock;
    QPushButton *m_btnResetTcpIp;
    QPushButton *m_btnClearRoute;
    QPushButton *m_btnResetAdapter;
    QComboBox *m_comboAdapter;
    QPushButton *m_btnRefreshAdapter;
    
    // UI组件 - 一键修复
    QGroupBox *m_groupFullRepair;
    QPushButton *m_btnFullRepair;
    QCheckBox *m_checkIncludeReset;
    
    // UI组件 - 网络诊断
    QGroupBox *m_groupDiagnose;
    QLineEdit *m_editTarget;
    QPushButton *m_btnPing;
    QPushButton *m_btnTraceroute;
    QPushButton *m_btnNslookup;
    QPushButton *m_btnNetstat;
    
    // UI组件 - 日志
    QGroupBox *m_groupLog;
    QTextEdit *m_textLog;
    QPushButton *m_btnClearLog;
};

#endif // NETWORKREPAIRWIDGET_H
