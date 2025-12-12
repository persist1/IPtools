#ifndef HANDLEMANAGER_H
#define HANDLEMANAGER_H

#include <QObject>
#include <QStringList>
#include <QtGlobal>

#ifdef Q_OS_WIN
    typedef unsigned long ProcessId;
#else
    typedef pid_t ProcessId;
#endif

// 进程信息结构体
struct ProcessInfo {
    QString processName;
    ProcessId processId;
    QString processPath;
    QStringList modules;
};

class HandleManager : public QObject
{
    Q_OBJECT
    
public:
    explicit HandleManager(QObject *parent = nullptr);
    ~HandleManager();
    
    // 搜索占用文件的进程
    void searchFileHandles(const QString &path);
    
    // 搜索进程加载的文件/模块
    void searchProcessFiles(const QString &processNameOrPid);
    
    // 根据端口查询占用该端口的进程
    void searchByPort(quint16 port);
    
    // 获取进程模块列表
    static QStringList getProcessModules(ProcessId processId);
    
    // 获取进程名称
    static QString getProcessName(ProcessId processId);
    
    // 检查文件是否被进程占用
    static bool isFileInUse(const QString &filePath, ProcessId processId);
    
    // 结束进程
    static bool killProcess(ProcessId processId);

signals:
    // 找到进程时发出
    void processFound(const ProcessInfo &info);
    
    // 搜索完成
    void searchFinished(int foundCount, const QString &message);
    
    // 错误信息
    void errorOccurred(const QString &error);
    
    // 状态更新
    void statusUpdate(const QString &status);
};

#endif // HANDLEMANAGER_H
