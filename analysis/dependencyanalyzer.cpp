#include "dependencyanalyzer.h"
#include <QProcess>
#include <QFileInfo>
#include <QDir>
#include <QRegularExpression>
#include <QSet>
#include <QHash>

#ifdef Q_OS_LINUX
#include <QFile>
#include <QTextStream>
#endif

DependencyAnalyzer::DependencyAnalyzer(QObject *parent)
    : QObject(parent)
{
}

DependencyAnalyzer::~DependencyAnalyzer()
{
}

QStringList DependencyAnalyzer::buildLibrarySearchPaths(const QStringList &hintPaths)
{
    QSet<QString> unique;
    for (const QString &path : hintPaths) {
        if (!path.isEmpty()) {
            unique.insert(QDir(path).absolutePath());
        }
    }

#ifdef Q_OS_LINUX
    QByteArray ldLibraryEnv = qgetenv("LD_LIBRARY_PATH");
    if (!ldLibraryEnv.isEmpty()) {
        const QStringList envPaths = QString::fromLocal8Bit(ldLibraryEnv).split(':', QString::SkipEmptyParts);
        for (const QString &path : envPaths) {
            if (!path.isEmpty()) {
                unique.insert(QDir(path).absolutePath());
            }
        }
    }

    const QStringList defaults = {
        QStringLiteral("/lib"),
        QStringLiteral("/usr/lib"),
        QStringLiteral("/lib64"),
        QStringLiteral("/usr/lib64"),
        QStringLiteral("/usr/local/lib"),
        QStringLiteral("/usr/local/lib64")
    };

    for (const QString &path : defaults) {
        unique.insert(path);
    }
#endif

    return unique.values();
}

QString DependencyAnalyzer::resolveLibraryPath(const QString &libName, const QStringList &hintPaths)
{
    if (libName.isEmpty()) {
        return QString();
    }

    QFileInfo directInfo(libName);
    if (directInfo.exists()) {
        return directInfo.canonicalFilePath();
    }

    const QStringList searchPaths = buildLibrarySearchPaths(hintPaths);
    for (const QString &dirPath : searchPaths) {
        QFileInfo candidate(QDir(dirPath).filePath(libName));
        if (candidate.exists()) {
            return candidate.canonicalFilePath();
        }
    }

#ifdef Q_OS_LINUX
    static bool cacheInitialized = false;
    static QHash<QString, QString> ldconfigCache;

    if (!cacheInitialized) {
        cacheInitialized = true;
        QProcess ldconfig;
        ldconfig.start("ldconfig", QStringList() << "-p");
        if (ldconfig.waitForFinished(2000)) {
            QString output = QString::fromLocal8Bit(ldconfig.readAllStandardOutput());
            QRegularExpression re("\\s*(\\S+)\\s+\\(.*\\)\\s+=>\\s+(\\S+)");
            const QStringList lines = output.split('\n', QString::SkipEmptyParts);
            for (const QString &line : lines) {
                QRegularExpressionMatch match = re.match(line);
                if (match.hasMatch()) {
                    const QString name = match.captured(1);
                    const QString path = match.captured(2);
                    if (!name.isEmpty() && !path.isEmpty()) {
                        ldconfigCache.insert(name, path);
                    }
                }
            }
        }
    }

    if (ldconfigCache.contains(libName)) {
        return ldconfigCache.value(libName);
    }
#endif

    return QString();
}

void DependencyAnalyzer::queryDependencies(const QString &filePath)
{
    emit statusUpdate(QString::fromUtf8("正在查询依赖库..."));
    
    QList<DependencyInfo> dependencies;
    QStringList warnings;

#ifdef Q_OS_LINUX
    auto addDependency = [&](const QString &name, const QString &path, const QString &note = QString()) {
        DependencyInfo info;
        info.name = name;
        info.path = path;
        info.note = note;
        dependencies.append(info);
    };

    auto canonicalize = [](const QString &path) -> QString {
        if (path.isEmpty()) {
            return QString();
        }
        QFileInfo info(path);
        if (info.exists()) {
            return info.canonicalFilePath();
        }
        return path;
    };

    bool parsedByLdd = false;
    bool staticBinary = false;

    QProcess process;
    process.start("ldd", QStringList() << filePath);
    if (!process.waitForFinished(5000)) {
        process.kill();
        warnings << QString::fromUtf8("ldd 查询超时");
    }

    QString lddOutput = QString::fromLocal8Bit(process.readAllStandardOutput());
    QString lddError = QString::fromLocal8Bit(process.readAllStandardError());

    if (!lddOutput.isEmpty()) {
        const QStringList lines = lddOutput.split('\n');
        for (const QString &line : lines) {
            QString trimmed = line.trimmed();
            if (trimmed.isEmpty()) {
                continue;
            }

            if (trimmed.contains(QStringLiteral("not a dynamic executable")) ||
                trimmed.contains(QStringLiteral("statically linked"))) {
                staticBinary = true;
                continue;
            }

            if (trimmed.startsWith(QStringLiteral("ldd:"))) {
                warnings << trimmed;
                continue;
            }

            QString dependencyName;
            QString path;
            QString note;

            if (trimmed.contains(QStringLiteral("=>"))) {
                QString left = trimmed.section(QStringLiteral("=>"), 0, 0).trimmed();
                QString right = trimmed.section(QStringLiteral("=>"), 1).trimmed();

                int addrIndex = right.indexOf(QStringLiteral(" ("));
                if (addrIndex != -1) {
                    note = right.mid(addrIndex).trimmed();
                    right = right.left(addrIndex).trimmed();
                }

                dependencyName = left;

                if (right.compare(QStringLiteral("not found"), Qt::CaseInsensitive) == 0) {
                    note = note.isEmpty() ? QString::fromUtf8("⚠ 未找到该库")
                                          : note + QString::fromUtf8("，且未找到该库");
                } else if (!right.isEmpty()) {
                    path = canonicalize(right);
                }
            } else {
                dependencyName = trimmed;
                int addrIndex = trimmed.indexOf(QStringLiteral(" ("));
                if (addrIndex != -1) {
                    note = trimmed.mid(addrIndex).trimmed();
                    trimmed = trimmed.left(addrIndex).trimmed();
                }
                path = canonicalize(trimmed);
            }

            if (!dependencyName.isEmpty()) {
                addDependency(dependencyName, path, note);
                parsedByLdd = true;
            }
        }
    }

    if (!lddError.trimmed().isEmpty()) {
        warnings << lddError.trimmed();
    }

    if ((!parsedByLdd || dependencies.isEmpty()) && !staticBinary) {
        // Fallback to readelf
        QProcess readelf;
        readelf.start("readelf", QStringList() << "-d" << filePath);
        if (!readelf.waitForFinished(5000)) {
            readelf.kill();
            warnings << QString::fromUtf8("readelf 查询超时");
        } else {
            QString readelfOutput = QString::fromLocal8Bit(readelf.readAllStandardOutput());
            QString readelfError = QString::fromLocal8Bit(readelf.readAllStandardError());

            if (readelfOutput.contains(QStringLiteral("There is no dynamic section"))) {
                staticBinary = true;
            }

            QRegularExpression regex(QStringLiteral("\\(NEEDED\\)\\s+Shared library:\\s*\\[(.+)\\]"));
            const QStringList lines = readelfOutput.split('\n', QString::SkipEmptyParts);
            bool found = false;
            for (const QString &line : lines) {
                QRegularExpressionMatch match = regex.match(line);
                if (match.hasMatch()) {
                    QString libName = match.captured(1).trimmed();
                    QString resolved = resolveLibraryPath(libName, {QFileInfo(filePath).absolutePath()});
                    QString note;
                    if (resolved.isEmpty()) {
                        note = QString::fromUtf8("⚠ 未在标准库路径中找到该库");
                        resolved = libName;
                    }
                    addDependency(libName, resolved, note);
                    found = true;
                }
            }

            if (!found && dependencies.isEmpty()) {
                if (!readelfError.trimmed().isEmpty()) {
                    warnings << readelfError.trimmed();
                } else if (!readelfOutput.trimmed().isEmpty()) {
                    warnings << QString::fromUtf8("readelf 输出: %1").arg(readelfOutput.trimmed());
                }
            }
        }
    }

    emit dependenciesReady(dependencies, warnings, staticBinary);

#elif defined(Q_OS_WIN)
    // Windows上尝试使用 dumpbin
    QProcess process;
    process.setProgram("dumpbin");
    process.setArguments(QStringList() << "/dependents" << filePath);
    process.start();
    
    if (!process.waitForFinished(5000)) {
        process.kill();
        emit errorOccurred(QString::fromUtf8("Windows平台需要安装 Visual Studio 的 dumpbin 工具"));
        return;
    }
    
    QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    QString appDir = QFileInfo(filePath).absolutePath();
    
    if (!output.isEmpty()) {
        // 解析 dumpbin 输出
        QStringList lines = output.split('\n', QString::SkipEmptyParts);
        bool inDependents = false;
        
        for (const QString &line : lines) {
            QString trimmed = line.trimmed();
            if (trimmed.contains("Image has the following dependencies")) {
                inDependents = true;
                continue;
            }
            if (inDependents && !trimmed.isEmpty() && trimmed.endsWith(".dll", Qt::CaseInsensitive)) {
                DependencyInfo info;
                info.name = trimmed;
                // 尝试解析 DLL 绝对路径
                info.path = resolveWindowsDllPath(trimmed, appDir);
                if (info.path.isEmpty()) {
                    info.note = QString::fromUtf8("⚠ 未找到该DLL");
                }
                dependencies.append(info);
            }
        }
        
        emit dependenciesReady(dependencies, warnings, false);
    } else {
        emit errorOccurred(QString::fromUtf8("无法获取依赖信息，请确保 dumpbin 工具可用"));
    }
    
#else
    Q_UNUSED(filePath);
    emit errorOccurred(QString::fromUtf8("此平台暂不支持依赖查询功能"));
#endif
}

void DependencyAnalyzer::querySymbols(const QString &filePath)
{
    emit statusUpdate(QString::fromUtf8("正在查询符号表..."));
    
    QList<SymbolInfo> symbols;
    int funcCount = 0;
    int dataCount = 0;
    QString warning;

#ifdef Q_OS_LINUX
    QProcess process;
    process.start("nm", QStringList() << "-D" << "--defined-only" << filePath);
    
    if (!process.waitForFinished(10000)) {
        process.kill();
        emit errorOccurred(QString::fromUtf8("查询超时"));
        return;
    }
    
    QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    QString errorText = QString::fromLocal8Bit(process.readAllStandardError());
    
    if (!output.isEmpty()) {
        QStringList lines = output.split('\n', QString::SkipEmptyParts);
        
        for (const QString &line : lines) {
            QStringList parts = line.split(QRegExp("\\s+"), QString::SkipEmptyParts);
            if (parts.size() >= 3) {
                SymbolInfo info;
                info.address = parts[0];
                info.type = parts[1];
                info.name = parts[2];
                
                if (info.type == "T" || info.type == "t") {
                    funcCount++;
                } else if (info.type == "D" || info.type == "d" || 
                          info.type == "B" || info.type == "b") {
                    dataCount++;
                }
                
                symbols.append(info);
            }
        }
        
        if (!errorText.isEmpty() && !errorText.contains("no symbols")) {
            warning = errorText;
        }
        
        emit symbolsReady(symbols, funcCount, dataCount, warning);
    } else {
        // 尝试查看所有符号
        process.start("nm", QStringList() << filePath);
        process.waitForFinished(10000);
        
        output = QString::fromLocal8Bit(process.readAllStandardOutput());
        
        if (!output.isEmpty()) {
            QStringList lines = output.split('\n', QString::SkipEmptyParts);
            
            for (const QString &line : lines) {
                QStringList parts = line.split(QRegExp("\\s+"), QString::SkipEmptyParts);
                if (parts.size() >= 2) {
                    SymbolInfo info;
                    if (parts.size() >= 3) {
                        info.address = parts[0];
                        info.type = parts[1];
                        info.name = parts[2];
                    } else {
                        info.type = parts[0];
                        info.name = parts[1];
                    }
                    symbols.append(info);
                }
            }
            
            warning = QString::fromUtf8("这是静态链接的可执行文件");
            emit symbolsReady(symbols, 0, 0, warning);
        } else {
            emit errorOccurred(QString::fromUtf8("无符号信息，文件可能已被 strip"));
        }
    }
    
#elif defined(Q_OS_WIN)
    QProcess process;
    process.setProgram("dumpbin");
    process.setArguments(QStringList() << "/exports" << filePath);
    process.start();
    
    if (!process.waitForFinished(10000)) {
        process.kill();
        emit errorOccurred(QString::fromUtf8("Windows平台需要安装 Visual Studio 的 dumpbin 工具"));
        return;
    }
    
    QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    
    if (!output.isEmpty()) {
        QStringList lines = output.split('\n', QString::SkipEmptyParts);
        
        for (const QString &line : lines) {
            QString trimmed = line.trimmed();
            // dumpbin exports 格式: ordinal hint RVA name
            QStringList parts = trimmed.split(QRegExp("\\s+"), QString::SkipEmptyParts);
            if (parts.size() >= 4) {
                bool ok;
                parts[0].toInt(&ok);
                if (ok) {
                    SymbolInfo info;
                    info.name = parts[3];
                    info.type = "T";  // 导出函数
                    info.address = parts[2];
                    symbols.append(info);
                    funcCount++;
                }
            }
        }
        
        emit symbolsReady(symbols, funcCount, dataCount, QString());
    } else {
        emit errorOccurred(QString::fromUtf8("无法获取导出函数信息"));
    }
    
#else
    Q_UNUSED(filePath);
    emit errorOccurred(QString::fromUtf8("此平台暂不支持符号查询功能"));
#endif
}

QString DependencyAnalyzer::resolveWindowsDllPath(const QString &dllName, const QString &appDir)
{
#ifdef Q_OS_WIN
    // Windows DLL 搜索顺序
    QStringList searchPaths;
    
    // 1. 应用程序所在目录
    searchPaths << appDir;
    
    // 2. 系统目录 (System32)
    QString systemRoot = qgetenv("SystemRoot");
    if (systemRoot.isEmpty()) {
        systemRoot = "C:/Windows";
    }
    searchPaths << systemRoot + "/System32";
    searchPaths << systemRoot + "/SysWOW64";  // 32位 DLL 在64位系统上的位置
    
    // 3. Windows 目录
    searchPaths << systemRoot;
    
    // 4. PATH 环境变量
    QString pathEnv = qgetenv("PATH");
    if (!pathEnv.isEmpty()) {
        QStringList paths = pathEnv.split(';', QString::SkipEmptyParts);
        for (const QString &path : paths) {
            if (!path.isEmpty()) {
                searchPaths << path;
            }
        }
    }
    
    // 搜索 DLL
    for (const QString &dir : searchPaths) {
        QString fullPath = QDir(dir).filePath(dllName);
        QFileInfo fi(fullPath);
        if (fi.exists()) {
            return fi.absoluteFilePath();
        }
    }
    
    return QString();
#else
    Q_UNUSED(dllName);
    Q_UNUSED(appDir);
    return QString();
#endif
}
