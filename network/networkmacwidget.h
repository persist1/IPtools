#ifndef NETWORKMACWIDGET_H
#define NETWORKMACWIDGET_H

#include <QWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QTextEdit>
#include <QCheckBox>
#include <QPushButton>
#include <QGroupBox>
#include <QLabel>
#include "networkmacmanager.h"

/**
 * @brief 网络与MAC配置模块Widget
 * 
 * 封装了所有网络与MAC相关的UI和逻辑，
 * 使mainwindow.cpp保持简洁。
 */
class NetworkMacWidget : public QWidget
{
    Q_OBJECT

public:
    explicit NetworkMacWidget(QWidget *parent = nullptr);
    ~NetworkMacWidget();

    // 初始化（加载配置）
    void initialize();
    
    // 获取管理器（供外部访问）
    NetworkMacManager* getManager() const { return m_manager; }

private slots:
    // 配置方案相关
    void onApplyProfile();
    void onSaveAsProfile();
    void onUpdateProfile();
    void onDeleteProfile();
    void onProfileSelectionChanged(int index);
    
    // 网卡和IP相关
    void onRefreshAdapters();
    void onViewCurrentIP();
    void onApplyManual();
    void onSetDHCP();
    void onIpModeChanged(int index);
    
    // MAC相关
    void onRestoreMac();
    void onEnableMacModify();
    void onSetMacOnly();  // 单独修改MAC地址
    
    // 配置文件相关
    void onReloadConfig();
    void onOpenConfigFile();
    
    // 日志相关
    void onClearLog();
    
    // 信号处理
    void onProfileApplied(const QString &profileId, bool success, const QString &message);
    void onOperationLog(const QString &message);
    void onOperationError(const QString &error);
    void onSystemAdaptersReady(const QList<NetworkAdapterInfo> &adapters);

private:
    // UI初始化
    void setupUI();
    void connectSignals();
    
    // 辅助函数
    void loadConfig();
    void updateProfileCombo();
    void updateAdapterCombo();
    void loadProfileDetails(const QString &profileId);
    void clearProfileDetails();
    void setIpFieldsEnabled(bool enabled);
    QString getSelectedAdapterId();
    QString getSelectedProfileId();
    void appendLog(const QString &message);
    void appendErrorLog(const QString &error);
    NetworkProfile collectCurrentProfile();
    
    // 管理器
    NetworkMacManager *m_manager;
    QString m_configFilePath;
    
    // UI组件 - 配置方案
    QGroupBox *m_groupProfile;
    QComboBox *m_comboProfile;
    QPushButton *m_btnApplyProfile;
    QLabel *m_labelProfileDesc;
    
    // UI组件 - 网卡选择
    QGroupBox *m_groupAdapter;
    QComboBox *m_comboAdapter;
    QPushButton *m_btnRefreshAdapters;
    QPushButton *m_btnViewCurrentIP;
    
    // UI组件 - IP配置
    QGroupBox *m_groupIpConfig;
    QComboBox *m_comboIpMode;
    QLineEdit *m_editIpAddress;
    QLineEdit *m_editSubnetMask;
    QLineEdit *m_editGateway;
    QLineEdit *m_editDnsPrimary;
    QLineEdit *m_editDnsSecondary;
    
    // UI组件 - MAC配置
    QGroupBox *m_groupMacConfig;
    QLineEdit *m_editMacAddress;
    QCheckBox *m_checkChangeMac;
    
    // UI组件 - 操作按钮
    QPushButton *m_btnApplyManual;
    QPushButton *m_btnSetDHCP;
    QPushButton *m_btnRestoreMac;
    QPushButton *m_btnEnableMacModify;
    QPushButton *m_btnSetMacOnly;  // 单独修改MAC
    
    // UI组件 - 配置管理
    QGroupBox *m_groupConfigManage;
    QPushButton *m_btnSaveAsProfile;
    QPushButton *m_btnUpdateProfile;
    QPushButton *m_btnDeleteProfile;
    QPushButton *m_btnReloadConfig;
    QPushButton *m_btnOpenConfigFile;
    
    // UI组件 - 日志
    QGroupBox *m_groupLog;
    QTextEdit *m_textLog;
    QPushButton *m_btnClearLog;
    
};

#endif // NETWORKMACWIDGET_H
