#include "handlemanager.h"
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QSet>

#ifdef Q_OS_WIN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#endif

#ifdef Q_OS_LINUX
#include <signal.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/types.h>
#endif

HandleManager::HandleManager(QObject *parent)
    : QObject(parent)
{
}

HandleManager::~HandleManager()
{
}

void HandleManager::searchFileHandles(const QString &path)
{
    emit statusUpdate(QString::fromUtf8("正在搜索..."));
    
#ifdef Q_OS_WIN
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        emit errorOccurred(QString::fromUtf8("无法创建进程快照！"));
        return;
    }
    
    PROCESSENTRY32W pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32W);
    
    int foundCount = 0;
    
    if (Process32FirstW(snapshot, &pe32)) {
        do {
            DWORD processId = pe32.th32ProcessID;
            
            HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, 
                                         FALSE, processId);
            if (hProcess) {
                wchar_t processPath[MAX_PATH] = {0};
                DWORD pathLen = GetModuleFileNameExW(hProcess, NULL, processPath, MAX_PATH);
                
                if (pathLen > 0) {
                    QString procPath = QString::fromWCharArray(processPath);
                    QString targetPath = QDir::toNativeSeparators(path);
                    
                    if (procPath.contains(targetPath, Qt::CaseInsensitive) ||
                        targetPath.contains(procPath, Qt::CaseInsensitive)) {
                        
                        ProcessInfo info;
                        info.processName = QString::fromWCharArray(pe32.szExeFile);
                        info.processId = processId;
                        info.processPath = procPath;
                        
                        emit processFound(info);
                        foundCount++;
                    }
                }
                
                CloseHandle(hProcess);
            }
        } while (Process32NextW(snapshot, &pe32));
    }
    
    CloseHandle(snapshot);
    
    QString message = foundCount == 0 
        ? QString::fromUtf8("未找到占用该文件的进程。\n注意：需要管理员权限才能检测所有进程。")
        : QString();
    emit searchFinished(foundCount, message);
    
#elif defined(Q_OS_LINUX)
    int foundCount = 0;
    
    QProcess process;
    QFileInfo targetInfo(path);
    QString targetPath = targetInfo.absoluteFilePath();
    QStringList arguments;

    if (targetInfo.isDir()) {
        arguments << "+D" << targetPath;
    } else {
        arguments << targetPath;
    }

    process.start("lsof", arguments);

    if (!process.waitForFinished(10000)) {
        process.kill();
        emit errorOccurred(QString::fromUtf8("lsof 执行超时"));
        return;
    }
    
    QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    QString errorText = QString::fromLocal8Bit(process.readAllStandardError());
    int exitCode = process.exitCode();

    if (!output.trimmed().isEmpty()) {
        QStringList lines = output.split('\n', QString::SkipEmptyParts);
        
        for (int i = 1; i < lines.size(); ++i) {
            QStringList parts = lines[i].split(QRegExp("\\s+"), QString::SkipEmptyParts);
            if (parts.size() >= 2) {
                QString processName = parts[0];
                QString pidStr = parts[1];
                bool ok;
                ProcessId pid = pidStr.toULong(&ok);
                
                if (ok) {
                    QString procPath = QString("/proc/%1/exe").arg(pid);
                    QFileInfo fi(procPath);
                    QString exePath = fi.symLinkTarget();
                    
                    ProcessInfo info;
                    info.processName = processName;
                    info.processId = pid;
                    info.processPath = exePath.isEmpty() ? QString::fromUtf8("无法访问") : exePath;
                    
                    emit processFound(info);
                    foundCount++;
                }
            }
        }

        QString message;
        if (foundCount == 0) {
            message = QString::fromUtf8("未找到占用该路径的进程。\n提示：可能需要 root 权限或安装 lsof 工具。");
        } else if (exitCode != 0) {
            message = QString::fromUtf8("lsof 返回了部分结果，信息可能不完整。");
        }
        emit searchFinished(foundCount, message);
    } else {
        if (errorText.trimmed().isEmpty()) {
            errorText = QString::fromUtf8("lsof 返回代码: %1").arg(exitCode);
        }
        emit errorOccurred(QString::fromUtf8("无法执行 lsof 查询：%1").arg(errorText));
    }
    
#else
    Q_UNUSED(path);
    emit errorOccurred(QString::fromUtf8("此功能暂不支持当前平台！"));
#endif
}

void HandleManager::searchProcessFiles(const QString &processNameOrPid)
{
    emit statusUpdate(QString::fromUtf8("正在搜索进程..."));
    
#ifdef Q_OS_WIN
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        emit errorOccurred(QString::fromUtf8("无法创建进程快照！"));
        return;
    }
    
    PROCESSENTRY32W pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32W);
    
    int foundCount = 0;
    
    // 判断是否为 PID
    bool isPid = false;
    DWORD targetPid = 0;
    bool ok;
    targetPid = processNameOrPid.toULong(&ok);
    isPid = ok && targetPid > 0;
    
    if (Process32FirstW(snapshot, &pe32)) {
        do {
            bool match = false;
            
            if (isPid) {
                match = (pe32.th32ProcessID == targetPid);
            } else {
                QString procName = QString::fromWCharArray(pe32.szExeFile);
                match = procName.contains(processNameOrPid, Qt::CaseInsensitive);
            }
            
            if (match) {
                DWORD processId = pe32.th32ProcessID;
                QString processName = QString::fromWCharArray(pe32.szExeFile);
                
                QStringList modules = getProcessModules(processId);
                
                if (!modules.isEmpty()) {
                    for (const QString &modulePath : modules) {
                        ProcessInfo info;
                        info.processName = processName;
                        info.processId = processId;
                        info.processPath = modulePath;
                        
                        emit processFound(info);
                        foundCount++;
                    }
                } else {
                    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, processId);
                    if (hProcess) {
                        wchar_t processPath[MAX_PATH] = {0};
                        DWORD pathLen = GetModuleFileNameExW(hProcess, NULL, processPath, MAX_PATH);
                        
                        if (pathLen > 0) {
                            ProcessInfo info;
                            info.processName = processName;
                            info.processId = processId;
                            info.processPath = QString::fromWCharArray(processPath);
                            
                            emit processFound(info);
                            foundCount++;
                        }
                        CloseHandle(hProcess);
                    }
                }
            }
        } while (Process32NextW(snapshot, &pe32));
    }
    
    CloseHandle(snapshot);
    
    QString message = foundCount == 0 
        ? QString::fromUtf8("未找到匹配的进程。\n注意：需要管理员权限才能访问所有进程。")
        : QString();
    emit searchFinished(foundCount, message);
    
#elif defined(Q_OS_LINUX)
    int foundCount = 0;
    
    bool isPid = false;
    pid_t targetPid = 0;
    bool ok;
    targetPid = processNameOrPid.toLong(&ok);
    isPid = ok && targetPid > 0;
    
    DIR *procDir = opendir("/proc");
    if (!procDir) {
        emit errorOccurred(QString::fromUtf8("无法打开 /proc 目录"));
        return;
    }
    
    struct dirent *entry;
    while ((entry = readdir(procDir)) != nullptr) {
        pid_t pid = atoi(entry->d_name);
        if (pid <= 0) continue;
        
        bool match = false;
        QString processName = getProcessName(pid);
        
        if (isPid) {
            match = (pid == targetPid);
        } else {
            match = processName.contains(processNameOrPid, Qt::CaseInsensitive);
        }
        
        if (match) {
            QStringList modules = getProcessModules(pid);
            
            for (const QString &modulePath : modules) {
                ProcessInfo info;
                info.processName = processName;
                info.processId = pid;
                info.processPath = modulePath;
                
                emit processFound(info);
                foundCount++;
            }
        }
    }
    
    closedir(procDir);
    
    QString message = foundCount == 0 
        ? QString::fromUtf8("未找到匹配的进程或无法访问进程信息。")
        : QString();
    emit searchFinished(foundCount, message);
    
#else
    Q_UNUSED(processNameOrPid);
    emit errorOccurred(QString::fromUtf8("此功能暂不支持当前平台！"));
#endif
}

void HandleManager::searchByPort(quint16 port)
{
    emit statusUpdate(QString::fromUtf8("正在查询端口 %1 ...").arg(port));
    
#ifdef Q_OS_WIN
    // 使用 netstat 命令查询端口占用
    QProcess process;
    process.start("netstat", QStringList() << "-ano");
    
    if (!process.waitForFinished(10000)) {
        process.kill();
        emit errorOccurred(QString::fromUtf8("netstat 执行超时"));
        return;
    }
    
    QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    QStringList lines = output.split('\n', QString::SkipEmptyParts);
    
    int foundCount = 0;
    QSet<DWORD> foundPids;  // 避免重复显示同一进程
    QString portStr = QString(":%1 ").arg(port);
    QString portStrAlt = QString(":%1\r").arg(port);  // Windows 换行可能带 \r
    
    for (const QString &line : lines) {
        // 检查是否包含目标端口
        if (line.contains(portStr) || line.contains(portStrAlt) || 
            line.contains(QString(":%1\t").arg(port))) {
            
            // 解析行获取 PID（最后一列）
            QStringList parts = line.split(QRegularExpression("\\s+"), QString::SkipEmptyParts);
            if (parts.size() >= 5) {
                bool ok;
                DWORD pid = parts.last().toULong(&ok);
                
                if (ok && pid > 0 && !foundPids.contains(pid)) {
                    foundPids.insert(pid);
                    
                    // 获取进程信息
                    QString processName = getProcessName(pid);
                    QString processPath;
                    
                    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, 
                                                 FALSE, pid);
                    if (hProcess) {
                        wchar_t path[MAX_PATH] = {0};
                        if (GetModuleFileNameExW(hProcess, NULL, path, MAX_PATH)) {
                            processPath = QString::fromWCharArray(path);
                        }
                        CloseHandle(hProcess);
                    }
                    
                    if (processPath.isEmpty()) {
                        processPath = QString::fromUtf8("无法获取路径（可能需要管理员权限）");
                    }
                    
                    // 提取连接信息（协议、本地地址、远程地址、状态）
                    QString protocol = parts.size() > 0 ? parts[0] : "";
                    QString localAddr = parts.size() > 1 ? parts[1] : "";
                    QString remoteAddr = parts.size() > 2 ? parts[2] : "";
                    QString state = parts.size() > 3 ? parts[3] : "";
                    
                    // 构建详细的路径信息，包含连接详情
                    QString detailPath = QString::fromUtf8("%1 [%2 %3 -> %4 %5]")
                        .arg(processPath)
                        .arg(protocol)
                        .arg(localAddr)
                        .arg(remoteAddr)
                        .arg(state);
                    
                    ProcessInfo info;
                    info.processName = processName;
                    info.processId = pid;
                    info.processPath = detailPath;
                    
                    emit processFound(info);
                    foundCount++;
                }
            }
        }
    }
    
    QString message = foundCount == 0 
        ? QString::fromUtf8("未找到占用端口 %1 的进程。\n注意：需要管理员权限才能查看所有进程。").arg(port)
        : QString();
    emit searchFinished(foundCount, message);
    
#elif defined(Q_OS_LINUX)
    int foundCount = 0;
    
    // 使用 lsof 或 ss 命令查询端口占用
    QProcess process;
    process.start("lsof", QStringList() << "-i" << QString(":%1").arg(port) << "-n" << "-P");
    
    if (!process.waitForFinished(10000)) {
        process.kill();
        emit errorOccurred(QString::fromUtf8("lsof 执行超时"));
        return;
    }
    
    QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    QStringList lines = output.split('\n', QString::SkipEmptyParts);
    
    QSet<pid_t> foundPids;
    
    for (int i = 1; i < lines.size(); ++i) {  // 跳过标题行
        QStringList parts = lines[i].split(QRegExp("\\s+"), QString::SkipEmptyParts);
        if (parts.size() >= 2) {
            QString processName = parts[0];
            bool ok;
            pid_t pid = parts[1].toLong(&ok);
            
            if (ok && pid > 0 && !foundPids.contains(pid)) {
                foundPids.insert(pid);
                
                QString procPath = QString("/proc/%1/exe").arg(pid);
                QFileInfo fi(procPath);
                QString exePath = fi.symLinkTarget();
                
                // 获取连接信息
                QString connInfo;
                if (parts.size() >= 9) {
                    connInfo = QString(" [%1 %2]").arg(parts[7]).arg(parts[8]);
                }
                
                ProcessInfo info;
                info.processName = processName;
                info.processId = pid;
                info.processPath = (exePath.isEmpty() ? QString::fromUtf8("无法访问") : exePath) + connInfo;
                
                emit processFound(info);
                foundCount++;
            }
        }
    }
    
    QString message = foundCount == 0 
        ? QString::fromUtf8("未找到占用端口 %1 的进程。\n提示：可能需要 root 权限或安装 lsof 工具。").arg(port)
        : QString();
    emit searchFinished(foundCount, message);
    
#else
    Q_UNUSED(port);
    emit errorOccurred(QString::fromUtf8("此功能暂不支持当前平台！"));
#endif
}

QString HandleManager::getProcessName(ProcessId processId)
{
#ifdef Q_OS_WIN
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, 
                                  FALSE, processId);
    if (hProcess) {
        wchar_t processName[MAX_PATH] = {0};
        if (GetModuleBaseNameW(hProcess, NULL, processName, MAX_PATH)) {
            CloseHandle(hProcess);
            return QString::fromWCharArray(processName);
        }
        CloseHandle(hProcess);
    }
    return QString::fromUtf8("未知");
#elif defined(Q_OS_LINUX)
    QString cmdlinePath = QString("/proc/%1/comm").arg(processId);
    QFile file(cmdlinePath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        QString name = in.readLine().trimmed();
        file.close();
        return name.isEmpty() ? QString::fromUtf8("未知") : name;
    }
    return QString::fromUtf8("未知");
#else
    Q_UNUSED(processId);
    return QString::fromUtf8("未知");
#endif
}

QStringList HandleManager::getProcessModules(ProcessId processId)
{
    QStringList modules;
    
#ifdef Q_OS_WIN
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, processId);
    
    if (hProcess) {
        HMODULE hMods[1024];
        DWORD cbNeeded;
        
        if (EnumProcessModules(hProcess, hMods, sizeof(hMods), &cbNeeded)) {
            for (unsigned int i = 0; i < (cbNeeded / sizeof(HMODULE)); i++) {
                wchar_t szModName[MAX_PATH];
                if (GetModuleFileNameExW(hProcess, hMods[i], szModName, MAX_PATH)) {
                    modules.append(QString::fromWCharArray(szModName));
                }
            }
        }
        CloseHandle(hProcess);
    }
#elif defined(Q_OS_LINUX)
    QString mapsPath = QString("/proc/%1/maps").arg(processId);
    QFile file(mapsPath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        QSet<QString> uniquePaths;
        
        while (!in.atEnd()) {
            QString line = in.readLine();
            QStringList parts = line.split(QRegExp("\\s+"));
            if (parts.size() >= 6) {
                QString path = parts.mid(5).join(" ").trimmed();
                if (!path.isEmpty() && !path.startsWith("[")) {
                    uniquePaths.insert(path);
                }
            }
        }
        file.close();
        modules = uniquePaths.toList();
    }
#else
    Q_UNUSED(processId);
#endif
    
    return modules;
}

bool HandleManager::isFileInUse(const QString &filePath, ProcessId processId)
{
    Q_UNUSED(filePath);
    Q_UNUSED(processId);
    return false;
}

bool HandleManager::killProcess(ProcessId processId)
{
#ifdef Q_OS_WIN
    HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, processId);
    if (hProcess) {
        bool result = TerminateProcess(hProcess, 0);
        CloseHandle(hProcess);
        return result;
    }
    return false;
#elif defined(Q_OS_LINUX)
    return (kill(processId, SIGKILL) == 0);
#else
    Q_UNUSED(processId);
    return false;
#endif
}
