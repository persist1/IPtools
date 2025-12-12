#ifndef DEPENDENCYANALYZER_H
#define DEPENDENCYANALYZER_H

#include <QObject>
#include <QStringList>

// 依赖信息结构体
struct DependencyInfo {
    QString name;
    QString path;
    QString note;
};

// 符号信息结构体
struct SymbolInfo {
    QString name;
    QString type;       // T=函数, D=数据, B=BSS等
    QString address;
};

class DependencyAnalyzer : public QObject
{
    Q_OBJECT
    
public:
    explicit DependencyAnalyzer(QObject *parent = nullptr);
    ~DependencyAnalyzer();
    
    // 查询依赖库
    void queryDependencies(const QString &filePath);
    
    // 查询符号表
    void querySymbols(const QString &filePath);

signals:
    // 依赖查询完成
    void dependenciesReady(const QList<DependencyInfo> &dependencies, 
                          const QStringList &warnings, 
                          bool isStatic);
    
    // 符号查询完成
    void symbolsReady(const QList<SymbolInfo> &symbols, 
                     int funcCount, 
                     int dataCount,
                     const QString &warning);
    
    // 错误信息
    void errorOccurred(const QString &error);
    
    // 状态更新
    void statusUpdate(const QString &status);

private:
    // 辅助函数
    static QStringList buildLibrarySearchPaths(const QStringList &hintPaths);
    static QString resolveLibraryPath(const QString &libName, const QStringList &hintPaths = QStringList());
    static QString resolveWindowsDllPath(const QString &dllName, const QString &appDir);
};

#endif // DEPENDENCYANALYZER_H
