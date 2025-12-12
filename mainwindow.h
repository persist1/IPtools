#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStandardItemModel>
#include <QMenu>
#include <QSettings>
#include "ipquerymanager.h"
#include "handlemanager.h"
#include "dependencyanalyzer.h"

class QEvent;
class NetworkMacWidget;   // 前向声明
class NetworkRepairWidget; // 前向声明

#ifdef Q_OS_WIN
#include <windows.h>
typedef DWORD ProcessId;
#else
typedef unsigned long ProcessId;
#endif

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    // 句柄查询相关
    void on_btnSearchHandle_clicked();
    void on_btnBrowse_clicked();
    void on_btnRefreshHandle_clicked();
    void on_btnSearchProcess_clicked();
    
    // 右键菜单
    void showContextMenu(const QPoint &pos);
    void showTextEditContextMenu(const QPoint &pos);
    void killSelectedProcess();
    void copySelectedColumn(int column);
    void copySelectedRow();
    
    // IP查询相关
    void on_btnGetMyIP_clicked();
    void on_btnQueryIP_clicked();
    
    // IPQueryManager 信号处理槽
    void onIPInfoReady(const IPInfo &info);
    void onRiskInfoReady(const IPInfo &info);
    void onQueryError(const QString &error);
    void onStatusUpdate(const QString &status);
    
    // API Key 配置
    void on_btnConfigApiKey_clicked();
    
    // 依赖分析相关
    void on_btnBrowseBinary_clicked();
    void on_btnQueryDeps_clicked();
    void on_btnQuerySymbols_clicked();
    
    // HandleManager 信号处理槽
    void onProcessFound(const ProcessInfo &info);
    void onHandleSearchFinished(int foundCount, const QString &message);
    void onHandleError(const QString &error);
    
    // DependencyAnalyzer 信号处理槽
    void onDependenciesReady(const QList<DependencyInfo> &dependencies, 
                            const QStringList &warnings, 
                            bool isStatic);
    void onSymbolsReady(const QList<SymbolInfo> &symbols, 
                       int funcCount, 
                       int dataCount,
                       const QString &warning);
    void onAnalysisError(const QString &error);

private:
    Ui::MainWindow *ui;
    
    // 模块管理器
    IPQueryManager *m_ipQueryManager;
    HandleManager *m_handleManager;
    DependencyAnalyzer *m_dependencyAnalyzer;
    
    // 网络与MAC模块（独立Widget）
    NetworkMacWidget *m_networkMacWidget;
    
    // 网络修复模块
    NetworkRepairWidget *m_networkRepairWidget;
    
    // 句柄查询相关
    QStandardItemModel *handleModel;
    
    // 辅助函数
    void loadApiKeys();
    void saveApiKeys();
    void setupNetworkMacTab();
    void setupNetworkRepairTab();
};
#endif // MAINWINDOW_H

