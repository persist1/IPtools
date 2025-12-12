#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "networkmacwidget.h"
#include "networkrepairwidget.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QNetworkInterface>
#include <QHostAddress>
#include <QMenu>
#include <QAction>
#include <QClipboard>
#include <QApplication>
#include <QProcess>
#include <QFile>
#include <QTextStream>
#include <QEvent>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QUrl>
#include <QRegularExpression>
#include <QSet>
#include <QtGlobal>
#include <QFont>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QColor>
#include <QPalette>
#include <QInputDialog>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QCursor>

#ifdef Q_OS_WIN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600  // Windows Vista or later
#endif
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#endif

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_ipQueryManager(new IPQueryManager(this))
    , m_handleManager(new HandleManager(this))
    , m_dependencyAnalyzer(new DependencyAnalyzer(this))
    , m_networkMacWidget(nullptr)
    , m_networkRepairWidget(nullptr)
    , handleModel(new QStandardItemModel(this))
{
    ui->setupUi(this);
    
    setWindowTitle(QString::fromUtf8("IP工具箱 - 句柄查询 & IP查询"));
    
    // 加载API Keys 并传递给 IPQueryManager
    loadApiKeys();
    
    // 设置拖放
    ui->lineEditBinaryPath->setAcceptDrops(true);
    ui->lineEditBinaryPath->installEventFilter(this);
    ui->lineEditPath->setAcceptDrops(true);
    ui->lineEditPath->installEventFilter(this);
    
    // 设置句柄查询表格模型
    handleModel->setColumnCount(3);
    handleModel->setHorizontalHeaderLabels(QStringList() 
        << QString::fromUtf8("进程名称") 
        << QString::fromUtf8("PID") 
        << QString::fromUtf8("进程路径"));
    ui->tableViewHandles->setModel(handleModel);
    ui->tableViewHandles->setContextMenuPolicy(Qt::CustomContextMenu);
    ui->tableViewHandles->horizontalHeader()->setStretchLastSection(true);
    ui->tableViewHandles->setColumnWidth(0, 200);
    ui->tableViewHandles->setColumnWidth(1, 80);
    ui->tableViewHandles->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableViewHandles->setSelectionBehavior(QAbstractItemView::SelectRows);
    
    // 设置文本框右键菜单
    ui->textEditDeps->setContextMenuPolicy(Qt::CustomContextMenu);
    ui->textEditSymbols->setContextMenuPolicy(Qt::CustomContextMenu);
    
    // 连接右键菜单信号
    connect(ui->tableViewHandles, &QTableView::customContextMenuRequested,
            this, &MainWindow::showContextMenu);
    connect(ui->textEditDeps, &QTextEdit::customContextMenuRequested,
            this, &MainWindow::showTextEditContextMenu);
    connect(ui->textEditSymbols, &QTextEdit::customContextMenuRequested,
            this, &MainWindow::showTextEditContextMenu);
    
    // 连接 IPQueryManager 信号
    connect(m_ipQueryManager, &IPQueryManager::ipInfoReady,
            this, &MainWindow::onIPInfoReady);
    connect(m_ipQueryManager, &IPQueryManager::riskInfoReady,
            this, &MainWindow::onRiskInfoReady);
    connect(m_ipQueryManager, &IPQueryManager::queryError,
            this, &MainWindow::onQueryError);
    connect(m_ipQueryManager, &IPQueryManager::statusUpdate,
            this, &MainWindow::onStatusUpdate);
    
    // 连接 HandleManager 信号
    connect(m_handleManager, &HandleManager::processFound,
            this, &MainWindow::onProcessFound);
    connect(m_handleManager, &HandleManager::searchFinished,
            this, &MainWindow::onHandleSearchFinished);
    connect(m_handleManager, &HandleManager::errorOccurred,
            this, &MainWindow::onHandleError);
    
    // 连接 DependencyAnalyzer 信号
    connect(m_dependencyAnalyzer, &DependencyAnalyzer::dependenciesReady,
            this, &MainWindow::onDependenciesReady);
    connect(m_dependencyAnalyzer, &DependencyAnalyzer::symbolsReady,
            this, &MainWindow::onSymbolsReady);
    connect(m_dependencyAnalyzer, &DependencyAnalyzer::errorOccurred,
            this, &MainWindow::onAnalysisError);
    
    // 下拉框选择变化时自动查询
    connect(ui->comboRiskSource, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::on_btnGetMyIP_clicked);
    
    // 初始化网络与MAC模块（独立Widget）
    setupNetworkMacTab();
    
    // 初始化网络修复模块
    setupNetworkRepairTab();
    
    // 设置默认标签页为"IP地址查询"（索引2）
    ui->tabWidget->setCurrentIndex(2);
    
    // 设置默认数据源为 IP-API（索引3）
    ui->comboRiskSource->setCurrentIndex(3);
    
    // 自动获取本机IP
    on_btnGetMyIP_clicked();
}

MainWindow::~MainWindow()
{
    delete ui;
}

// 浏览文件/文件夹
void MainWindow::on_btnBrowse_clicked()
{
    // 弹出菜单让用户选择浏览文件还是文件夹
    QMenu menu(this);
    QAction *actFile = menu.addAction(QString::fromUtf8("选择文件"));
    QAction *actFolder = menu.addAction(QString::fromUtf8("选择文件夹"));
    
    QAction *selected = menu.exec(QCursor::pos());
    
    QString path;
    if (selected == actFile) {
        path = QFileDialog::getOpenFileName(this, 
            QString::fromUtf8("选择文件"), 
            "", 
            QString::fromUtf8("所有文件 (*.*)"));
    } else if (selected == actFolder) {
        path = QFileDialog::getExistingDirectory(this,
            QString::fromUtf8("选择文件夹"),
            "",
            QFileDialog::ShowDirsOnly);
    }
    
    if (!path.isEmpty()) {
        ui->lineEditPath->setText(path);
    }
}

// 搜索句柄
void MainWindow::on_btnSearchHandle_clicked()
{
    QString path = ui->lineEditPath->text().trimmed();
    
    if (path.isEmpty()) {
        QMessageBox::warning(this, 
            QString::fromUtf8("警告"), 
            QString::fromUtf8("请输入文件路径！"));
        return;
    }
    
    QFileInfo fileInfo(path);
    if (!fileInfo.exists()) {
        QMessageBox::warning(this, 
            QString::fromUtf8("警告"), 
            QString::fromUtf8("文件或路径不存在！"));
        return;
    }
    
    handleModel->removeRows(0, handleModel->rowCount());
    ui->labelHandleStatus->setText(QString::fromUtf8("正在搜索..."));
    m_handleManager->searchFileHandles(path);
}

// 刷新句柄查询
void MainWindow::on_btnRefreshHandle_clicked()
{
    if (!ui->lineEditPath->text().isEmpty()) {
        on_btnSearchHandle_clicked();
    }
}

// 获取本机公网IP
void MainWindow::on_btnGetMyIP_clicked()
{
    ui->textEditMyIP->clear();
    
    // 显示局域网IP
    ui->textEditMyIP->append(QString::fromUtf8("╔═══════════════════════════════════════════════╗"));
    ui->textEditMyIP->append(QString::fromUtf8("║         本机局域网IP地址信息                  ║"));
    ui->textEditMyIP->append(QString::fromUtf8("╚═══════════════════════════════════════════════╝"));
    ui->textEditMyIP->append(IPQueryManager::getLocalIPAddresses());
    ui->textEditMyIP->append("");
    
    ui->textEditMyIP->append(QString::fromUtf8("╔═══════════════════════════════════════════════╗"));
    ui->textEditMyIP->append(QString::fromUtf8("║         本机公网IP地址信息                    ║"));
    ui->textEditMyIP->append(QString::fromUtf8("╚═══════════════════════════════════════════════╝"));
    
    // 使用 IPQueryManager 查询
    int sourceIndex = ui->comboRiskSource->currentIndex();
    m_ipQueryManager->queryMyIP(static_cast<DataSource>(sourceIndex));
}

// 查询指定IP
void MainWindow::on_btnQueryIP_clicked()
{
    QString ip = ui->lineEditQueryIP->text().trimmed();
    
    if (ip.isEmpty()) {
        QMessageBox::warning(this, 
            QString::fromUtf8("警告"), 
            QString::fromUtf8("请输入要查询的IP地址！"));
        return;
    }
    
    ui->textEditIPResult->append(QString::fromUtf8("\n========== 查询IP: %1 ==========").arg(ip));
    
    int sourceIndex = ui->comboRiskSource->currentIndex();
    m_ipQueryManager->queryIP(ip, static_cast<DataSource>(sourceIndex));
}

// ============== IPQueryManager 信号处理槽 ==============

// IP 信息就绪
void MainWindow::onIPInfoReady(const IPInfo &info)
{
    ui->textEditMyIP->append(QString::fromUtf8("🌐 公网IP地址: %1").arg(info.ip));
    ui->textEditMyIP->append(QString::fromUtf8("📍 国家地区:   %1").arg(info.country));
    ui->textEditMyIP->append(QString::fromUtf8("📍 省份:       %1").arg(info.region));
    ui->textEditMyIP->append(QString::fromUtf8("📍 城市:       %1").arg(info.city));
    ui->textEditMyIP->append(QString::fromUtf8("🏢 运营商:     %1").arg(info.isp));
    
    if (!info.asn.isEmpty()) {
        ui->textEditMyIP->append(QString::fromUtf8("📡 ASN:        %1").arg(info.asn));
    }
    if (!info.usageType.isEmpty()) {
        // 翻译 IP 类型
        QString ipTypeZh = info.usageType;
        if (info.usageType == "Hosting") ipTypeZh = QString::fromUtf8("托管/数据中心");
        else if (info.usageType == "ISP") ipTypeZh = QString::fromUtf8("住宅宽带");
        else if (info.usageType == "Business") ipTypeZh = QString::fromUtf8("商业网络");
        ui->textEditMyIP->append(QString::fromUtf8("📋 IP类型:     %1").arg(ipTypeZh));
    }
    if (!info.timezone.isEmpty()) {
        ui->textEditMyIP->append(QString::fromUtf8("🕐 时区:       %1").arg(info.timezone));
    }
    if (info.lat != 0 || info.lon != 0) {
        ui->textEditMyIP->append(QString::fromUtf8("🧭 经纬度:     %1, %2").arg(info.lat).arg(info.lon));
    }
    ui->textEditMyIP->append(QString::fromUtf8("⏰ 查询时间:   %1")
        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss")));
    
    // 显示检测信息
    if (info.isProxy || info.isHosting) {
        QString detectionInfo;
        if (info.isProxy) detectionInfo += QString::fromUtf8("代理 ");
        if (info.isHosting) detectionInfo += QString::fromUtf8("托管 ");
        ui->textEditMyIP->append(QString::fromUtf8("🔍 检测标记:   %1").arg(detectionInfo.trimmed()));
    }
    
    ui->textEditMyIP->append(QString::fromUtf8("⏳ 正在查询风控值..."));
}

// 风控信息就绪
void MainWindow::onRiskInfoReady(const IPInfo &info)
{
    if (info.risk < 0) {
        ui->textEditMyIP->append(QString::fromUtf8("⚠ 风控值查询失败"));
        return;
    }
    
    QColor color;
    if (info.risk <= 15) color = QColor("#006400");
    else if (info.risk <= 25) color = QColor("#008000");
    else if (info.risk <= 40) color = QColor("#9ACD32");
    else if (info.risk <= 50) color = QColor("#FFD700");
    else if (info.risk <= 70) color = QColor("#FF8C00");
    else color = QColor("#FF0000");
    
    QTextCursor cursor = ui->textEditMyIP->textCursor();
    cursor.movePosition(QTextCursor::End);
    ui->textEditMyIP->setTextCursor(cursor);
    
    QTextCharFormat format;
    format.setForeground(color);
    format.setFontWeight(QFont::Bold);
    
    QString line = QString::fromUtf8("⚠ 风控值: %1  （%2）").arg(info.risk).arg(info.riskLevel);
    cursor.insertText(line, format);
    cursor.insertBlock();
    
    // 来源说明
    QTextCharFormat sourceFormat;
    sourceFormat.setForeground(Qt::gray);
    cursor.insertText(QString::fromUtf8("    (数据来源: %1)").arg(info.source), sourceFormat);
    cursor.insertBlock();
    
    // 风险说明
    QTextCharFormat descFormat;
    descFormat.setForeground(color);
    cursor.insertText(QString::fromUtf8("风控值代表 IP 的风险程度，值越大风险越高；50 以内整体安全，70 以上可直接拉黑。"), descFormat);
    cursor.insertBlock();
    
    // 恢复默认格式
    QTextCharFormat defaultFormat;
    defaultFormat.setForeground(QColor(Qt::black));
    defaultFormat.setFontWeight(QFont::Normal);
    cursor.setCharFormat(defaultFormat);
    ui->textEditMyIP->setCurrentCharFormat(defaultFormat);
}

// 查询出错
void MainWindow::onQueryError(const QString &error)
{
    ui->textEditMyIP->append(QString::fromUtf8("⚠ %1").arg(error));
}

// 状态更新
void MainWindow::onStatusUpdate(const QString &status)
{
    ui->textEditMyIP->append(status);
}

// 显示右键菜单
void MainWindow::showContextMenu(const QPoint &pos)
{
    QModelIndex index = ui->tableViewHandles->indexAt(pos);
    if (!index.isValid()) {
        return;
    }
    
    QMenu contextMenu(this);
    QAction *copyProcessAction = contextMenu.addAction(QString::fromUtf8("📋 复制进程名称"));
    QAction *copyPidAction = contextMenu.addAction(QString::fromUtf8("📋 复制PID"));
    QAction *copyPathAction = contextMenu.addAction(QString::fromUtf8("📋 复制路径"));
    QAction *copyRowAction = contextMenu.addAction(QString::fromUtf8("📋 复制整行信息"));
    contextMenu.addSeparator();
    QAction *killAction = contextMenu.addAction(QString::fromUtf8("🔴 结束进程"));
    contextMenu.addSeparator();
    QAction *refreshAction = contextMenu.addAction(QString::fromUtf8("🔄 刷新列表"));
    
    QAction *selectedAction = contextMenu.exec(ui->tableViewHandles->viewport()->mapToGlobal(pos));
    
    if (selectedAction == copyProcessAction) {
        copySelectedColumn(0);
    } else if (selectedAction == copyPidAction) {
        copySelectedColumn(1);
    } else if (selectedAction == copyPathAction) {
        copySelectedColumn(2);
    } else if (selectedAction == copyRowAction) {
        copySelectedRow();
    } else if (selectedAction == killAction) {
        killSelectedProcess();
    } else if (selectedAction == refreshAction) {
        on_btnRefreshHandle_clicked();
    }
}

// 杀死选中的进程
void MainWindow::killSelectedProcess()
{
    QModelIndexList selection = ui->tableViewHandles->selectionModel()->selectedRows();
    if (selection.isEmpty()) {
        return;
    }
    
    int row = selection.first().row();
    QString processName = handleModel->item(row, 0)->text();
    QString pidStr = handleModel->item(row, 1)->text();
    
    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(this,
        QString::fromUtf8("确认结束进程"),
        QString::fromUtf8("确定要结束进程 %1 (PID: %2) 吗？\n\n警告：强制结束进程可能导致数据丢失！")
            .arg(processName).arg(pidStr),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        ProcessId pid = pidStr.toULong();
        if (HandleManager::killProcess(pid)) {
            QMessageBox::information(this,
                QString::fromUtf8("成功"),
                QString::fromUtf8("进程已成功结束！"));
            on_btnRefreshHandle_clicked();
        } else {
            QMessageBox::critical(this,
                QString::fromUtf8("失败"),
                QString::fromUtf8("无法结束进程！\n可能需要管理员/root权限。"));
        }
    }
}

void MainWindow::copySelectedColumn(int column)
{
    if (column < 0 || column >= handleModel->columnCount()) {
        return;
    }

    QModelIndexList selection = ui->tableViewHandles->selectionModel()->selectedRows(column);
    if (selection.isEmpty()) {
        return;
    }

    QString text = selection.first().data().toString();
    QApplication::clipboard()->setText(text);

    const QString preview = text.left(60);
    ui->labelHandleStatus->setText(QString::fromUtf8("已复制: %1%2")
        .arg(preview)
        .arg(text.length() > preview.length() ? QString::fromUtf8("...") : QString()));
}

void MainWindow::copySelectedRow()
{
    QModelIndexList selection = ui->tableViewHandles->selectionModel()->selectedRows();
    if (selection.isEmpty()) {
        return;
    }

    int row = selection.first().row();
    QStringList parts;
    for (int col = 0; col < handleModel->columnCount(); ++col) {
        QStandardItem *item = handleModel->item(row, col);
        parts << (item ? item->text() : QString());
    }

    QString text = parts.join("\t");
    QApplication::clipboard()->setText(text);

    ui->labelHandleStatus->setText(QString::fromUtf8("已复制整行信息"));
}

// 文本编辑框右键菜单
void MainWindow::showTextEditContextMenu(const QPoint &pos)
{
    QTextEdit *textEdit = qobject_cast<QTextEdit*>(sender());
    if (!textEdit) {
        return;
    }
    
    QMenu contextMenu(this);
    QAction *copyAllAction = contextMenu.addAction(QString::fromUtf8("📋 复制全部内容"));
    QAction *copySelectedAction = nullptr;
    
    if (!textEdit->textCursor().selectedText().isEmpty()) {
        copySelectedAction = contextMenu.addAction(QString::fromUtf8("📋 复制选中内容"));
    }
    
    contextMenu.addSeparator();
    QAction *clearAction = contextMenu.addAction(QString::fromUtf8("🗑 清空"));
    
    QAction *selectedAction = contextMenu.exec(textEdit->mapToGlobal(pos));
    
    if (selectedAction == copyAllAction) {
        QApplication::clipboard()->setText(textEdit->toPlainText());
        QString widgetName = textEdit->objectName();
        if (widgetName == "textEditDeps") {
            // 可以在状态栏显示提示，但这个界面没有状态栏，可以暂时忽略
        }
    } else if (selectedAction == copySelectedAction) {
        QApplication::clipboard()->setText(textEdit->textCursor().selectedText().replace(QChar(0x2029), '\n'));
    } else if (selectedAction == clearAction) {
        textEdit->clear();
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == ui->lineEditBinaryPath || watched == ui->lineEditPath) && event) {
        if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
            QDragEnterEvent *dragEvent = static_cast<QDragEnterEvent*>(event);
            if (dragEvent && dragEvent->mimeData()->hasUrls()) {
                dragEvent->acceptProposedAction();
                return true;
            }
        } else if (event->type() == QEvent::Drop) {
            QDropEvent *dropEvent = static_cast<QDropEvent*>(event);
            if (dropEvent && dropEvent->mimeData()->hasUrls()) {
                const QList<QUrl> urls = dropEvent->mimeData()->urls();
                if (!urls.isEmpty()) {
                    const QString localPath = urls.first().toLocalFile();
                    if (!localPath.isEmpty()) {
                        if (watched == ui->lineEditBinaryPath) {
                            ui->lineEditBinaryPath->setText(localPath);
                        } else if (watched == ui->lineEditPath) {
                            ui->lineEditPath->setText(localPath);
                        }
                        dropEvent->acceptProposedAction();
                        return true;
                    }
                }
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}

// 进程查询按钮点击
void MainWindow::on_btnSearchProcess_clicked()
{
    QString input = ui->lineEditProcess->text().trimmed();
    
    if (input.isEmpty()) {
        QMessageBox::warning(this,
            QString::fromUtf8("警告"),
            QString::fromUtf8("请输入进程名称、PID或端口号！"));
        return;
    }
    
    handleModel->removeRows(0, handleModel->rowCount());
    
    // 检查是否为端口号查询（以 : 或 port: 开头）
    bool isPortQuery = false;
    quint16 port = 0;
    
    if (input.startsWith(":")) {
        // 格式: :8080
        bool ok;
        port = input.mid(1).toUShort(&ok);
        isPortQuery = ok && port > 0;
    } else if (input.toLower().startsWith("port:")) {
        // 格式: port:8080
        bool ok;
        port = input.mid(5).trimmed().toUShort(&ok);
        isPortQuery = ok && port > 0;
    } else {
        // 检查是否为纯数字且在有效端口范围内
        // 注意：纯数字可能是PID也可能是端口，优先当作PID处理
        // 用户可以用 :端口 或 port:端口 格式明确指定端口查询
    }
    
    if (isPortQuery) {
        ui->labelHandleStatus->setText(QString::fromUtf8("正在查询端口 %1 ...").arg(port));
        m_handleManager->searchByPort(port);
    } else {
        ui->labelHandleStatus->setText(QString::fromUtf8("正在搜索进程..."));
        m_handleManager->searchProcessFiles(input);
    }
}

// 浏览二进制文件
void MainWindow::on_btnBrowseBinary_clicked()
{
    QString filter;
#ifdef Q_OS_WIN
    filter = QString::fromUtf8("可执行文件和库 (*.exe *.dll);;所有文件 (*.*)");
#else
    filter = QString::fromUtf8("共享库和可执行文件 (*.so *.so.*);;所有文件 (*)");
#endif
    
    QString path = QFileDialog::getOpenFileName(this,
        QString::fromUtf8("选择二进制文件"),
        "",
        filter);
    
    if (!path.isEmpty()) {
        ui->lineEditBinaryPath->setText(path);
    }
}

// 查询依赖
void MainWindow::on_btnQueryDeps_clicked()
{
    QString path = ui->lineEditBinaryPath->text().trimmed();
    
    if (path.isEmpty()) {
        QMessageBox::warning(this,
            QString::fromUtf8("警告"),
            QString::fromUtf8("请选择二进制文件！"));
        return;
    }
    
    QFileInfo fileInfo(path);
    if (!fileInfo.exists()) {
        QMessageBox::warning(this,
            QString::fromUtf8("警告"),
            QString::fromUtf8("文件不存在！"));
        return;
    }
    
    ui->textEditDeps->clear();
    ui->textEditDeps->append(QString::fromUtf8("正在查询依赖库...\n"));
    m_dependencyAnalyzer->queryDependencies(path);
}

// 查询符号
void MainWindow::on_btnQuerySymbols_clicked()
{
    QString path = ui->lineEditBinaryPath->text().trimmed();
    
    if (path.isEmpty()) {
        QMessageBox::warning(this,
            QString::fromUtf8("警告"),
            QString::fromUtf8("请选择二进制文件！"));
        return;
    }
    
    QFileInfo fileInfo(path);
    if (!fileInfo.exists()) {
        QMessageBox::warning(this,
            QString::fromUtf8("警告"),
            QString::fromUtf8("文件不存在！"));
        return;
    }
    
    ui->textEditSymbols->clear();
    ui->textEditSymbols->append(QString::fromUtf8("正在查询符号表...\n"));
    m_dependencyAnalyzer->querySymbols(path);
}

// ============== HandleManager 信号处理槽 ==============

void MainWindow::onProcessFound(const ProcessInfo &info)
{
    QList<QStandardItem*> rowItems;
    rowItems << new QStandardItem(info.processName);
    rowItems << new QStandardItem(QString::number(info.processId));
    rowItems << new QStandardItem(info.processPath);
    handleModel->appendRow(rowItems);
}

void MainWindow::onHandleSearchFinished(int foundCount, const QString &message)
{
    ui->labelHandleStatus->setText(
        QString::fromUtf8("搜索完成，找到 %1 个相关进程/文件").arg(foundCount));
    
    if (!message.isEmpty()) {
        QMessageBox::information(this, QString::fromUtf8("提示"), message);
    }
}

void MainWindow::onHandleError(const QString &error)
{
    ui->labelHandleStatus->setText(QString::fromUtf8("搜索失败"));
    QMessageBox::critical(this, QString::fromUtf8("错误"), error);
}

// ============== DependencyAnalyzer 信号处理槽 ==============

void MainWindow::onDependenciesReady(const QList<DependencyInfo> &dependencies, 
                                     const QStringList &warnings, 
                                     bool isStatic)
{
    ui->textEditDeps->clear();
    
    // 将缺失的依赖排在前面
    QList<DependencyInfo> sortedDeps;
    QList<DependencyInfo> missingDeps;
    QList<DependencyInfo> foundDeps;
    
    for (const DependencyInfo &info : dependencies) {
        if (info.path.isEmpty()) {
            missingDeps.append(info);
        } else {
            foundDeps.append(info);
        }
    }
    sortedDeps = missingDeps + foundDeps;
    int missingCount = missingDeps.size();
    
    ui->textEditDeps->append(QString::fromUtf8("╔═══════════════════════════════════════════════╗"));
    ui->textEditDeps->append(QString::fromUtf8("║              依赖库列表                        ║"));
    ui->textEditDeps->append(QString::fromUtf8("╚═══════════════════════════════════════════════╝\n"));

    // 如果有缺失的依赖，显示警告
    if (missingCount > 0) {
        QTextCursor cursor = ui->textEditDeps->textCursor();
        cursor.movePosition(QTextCursor::End);
        
        QTextCharFormat redFormat;
        redFormat.setForeground(QColor("#FF0000"));
        redFormat.setFontWeight(QFont::Bold);
        
        cursor.insertText(QString::fromUtf8("⚠ 发现 %1 个缺失的依赖库！\n\n").arg(missingCount), redFormat);
        ui->textEditDeps->setTextCursor(cursor);
    }

    if (!sortedDeps.isEmpty()) {
        int index = 1;
        for (const DependencyInfo &info : sortedDeps) {
            bool isMissing = info.path.isEmpty();
            
            QTextCursor cursor = ui->textEditDeps->textCursor();
            cursor.movePosition(QTextCursor::End);
            
            if (isMissing) {
                // 缺失的依赖用红色显示
                QTextCharFormat redFormat;
                redFormat.setForeground(QColor("#FF0000"));
                redFormat.setFontWeight(QFont::Bold);
                
                cursor.insertText(QString::fromUtf8("%1. ❌ %2").arg(index).arg(info.name), redFormat);
                cursor.insertBlock();
                
                if (!info.note.isEmpty()) {
                    cursor.insertText(QString::fromUtf8("    %1").arg(info.note), redFormat);
                    cursor.insertBlock();
                }
            } else {
                // 正常的依赖用默认颜色
                QTextCharFormat normalFormat;
                normalFormat.setForeground(QColor(Qt::black));
                
                cursor.insertText(QString::fromUtf8("%1. ✅ %2").arg(index).arg(info.name), normalFormat);
                cursor.insertBlock();
                cursor.insertText(QString::fromUtf8("    ➜ %1").arg(info.path), normalFormat);
                cursor.insertBlock();
            }
            
            cursor.insertBlock();  // 空行
            ui->textEditDeps->setTextCursor(cursor);
            ++index;
        }

        ui->textEditDeps->append(QString::fromUtf8("════════════════════════════════════════════════"));
        if (missingCount > 0) {
            QTextCursor cursor = ui->textEditDeps->textCursor();
            cursor.movePosition(QTextCursor::End);
            QTextCharFormat redFormat;
            redFormat.setForeground(QColor("#FF0000"));
            cursor.insertText(QString::fromUtf8("❌ 缺失: %1 个").arg(missingCount), redFormat);
            cursor.insertText(QString::fromUtf8("  |  "));
            QTextCharFormat greenFormat;
            greenFormat.setForeground(QColor("#006400"));
            cursor.insertText(QString::fromUtf8("✅ 已找到: %1 个").arg(sortedDeps.size() - missingCount), greenFormat);
            cursor.insertBlock();
        } else {
            ui->textEditDeps->append(QString::fromUtf8("✅ 共找到 %1 个依赖项，全部可用").arg(sortedDeps.size()));
        }
    } else {
        if (isStatic) {
            ui->textEditDeps->append(QString::fromUtf8("⚠ 该文件似乎为静态链接或不包含动态依赖。"));
        } else {
            ui->textEditDeps->append(QString::fromUtf8("❌ 未能解析出任何依赖项。"));
        }
    }

    if (!warnings.isEmpty()) {
        ui->textEditDeps->append(QString());
        ui->textEditDeps->append(QString::fromUtf8("⚠ 提示/警告:"));
        for (const QString &warning : warnings) {
            ui->textEditDeps->append(QStringLiteral("- %1").arg(warning));
        }
    }
    
    // 恢复默认格式
    QTextCharFormat defaultFormat;
    defaultFormat.setForeground(QColor(Qt::black));
    ui->textEditDeps->setCurrentCharFormat(defaultFormat);
}

void MainWindow::onSymbolsReady(const QList<SymbolInfo> &symbols, 
                                int funcCount, 
                                int dataCount,
                                const QString &warning)
{
    ui->textEditSymbols->clear();
    ui->textEditSymbols->append(QString::fromUtf8("╔═══════════════════════════════════════════════╗"));
    ui->textEditSymbols->append(QString::fromUtf8("║           动态符号表（导出函数）               ║"));
    ui->textEditSymbols->append(QString::fromUtf8("╚═══════════════════════════════════════════════╝\n"));
    
    if (!warning.isEmpty() && warning.contains(QString::fromUtf8("静态"))) {
        ui->textEditSymbols->append(QString::fromUtf8("⚠ 注意：%1\n").arg(warning));
    }
    
    int displayCount = 0;
    for (const SymbolInfo &info : symbols) {
        if (displayCount >= 1000) {
            ui->textEditSymbols->append(QString::fromUtf8("\n... (共 %1 个符号，仅显示前 1000 个)").arg(symbols.size()));
            break;
        }
        
        if (info.type == "T" || info.type == "t") {
            ui->textEditSymbols->append(QString::fromUtf8("🔵 [函数] %1").arg(info.name));
        } else if (info.type == "D" || info.type == "d" || 
                  info.type == "B" || info.type == "b") {
            ui->textEditSymbols->append(QString::fromUtf8("🟢 [数据] %1").arg(info.name));
        } else {
            ui->textEditSymbols->append(QString::fromUtf8("⚪ [其他] %1 (%2)").arg(info.name).arg(info.type));
        }
        displayCount++;
    }
    
    ui->textEditSymbols->append(QString::fromUtf8("\n════════════════════════════════════════════════"));
    if (funcCount > 0 || dataCount > 0) {
        ui->textEditSymbols->append(QString::fromUtf8("✅ 统计: %1 个函数, %2 个数据符号").arg(funcCount).arg(dataCount));
    } else {
        ui->textEditSymbols->append(QString::fromUtf8("✅ 共找到 %1 个符号").arg(symbols.size()));
    }
    
    if (!warning.isEmpty() && !warning.contains(QString::fromUtf8("静态"))) {
        ui->textEditSymbols->append(QString::fromUtf8("\n⚠ 警告: %1").arg(warning));
    }
}

void MainWindow::onAnalysisError(const QString &error)
{
    // 检查是哪个功能的错误
    if (ui->textEditDeps->toPlainText().contains(QString::fromUtf8("正在查询"))) {
        ui->textEditDeps->clear();
        ui->textEditDeps->append(QString::fromUtf8("❌ %1").arg(error));
    }
    if (ui->textEditSymbols->toPlainText().contains(QString::fromUtf8("正在查询"))) {
        ui->textEditSymbols->clear();
        ui->textEditSymbols->append(QString::fromUtf8("❌ %1").arg(error));
    }
}

// ============== API Key 管理 ==============

// 加载API Keys
void MainWindow::loadApiKeys()
{
    QSettings settings("IPtools", "IPtools");
    QString apiKey = settings.value("AbuseIPDB_ApiKey", "").toString();
    m_ipQueryManager->setAbuseIPDBKey(apiKey);
}

// 保存API Keys
void MainWindow::saveApiKeys()
{
    QSettings settings("IPtools", "IPtools");
    settings.setValue("AbuseIPDB_ApiKey", m_ipQueryManager->getAbuseIPDBKey());
}

// API Key 配置对话框
void MainWindow::on_btnConfigApiKey_clicked()
{
    bool ok;
    QString key = QInputDialog::getText(this,
        QString::fromUtf8("配置 API Key"),
        QString::fromUtf8("请输入 AbuseIPDB API Key:\n(免费注册: https://www.abuseipdb.com/register)"),
        QLineEdit::Normal,
        m_ipQueryManager->getAbuseIPDBKey(),
        &ok);
    
    if (ok) {
        m_ipQueryManager->setAbuseIPDBKey(key.trimmed());
        saveApiKeys();
        
        if (!key.trimmed().isEmpty()) {
            QMessageBox::information(this,
                QString::fromUtf8("成功"),
                QString::fromUtf8("AbuseIPDB API Key 已保存！"));
        }
    }
}

// ============== 网络与MAC模块 ==============

void MainWindow::setupNetworkMacTab()
{
    // 创建网络与MAC模块Widget
    m_networkMacWidget = new NetworkMacWidget(this);
    
    // 找到"网络与MAC"标签页的索引并替换
    int tabIndex = -1;
    for (int i = 0; i < ui->tabWidget->count(); ++i) {
        if (ui->tabWidget->tabText(i).contains(QString::fromUtf8("网络"))) {
            tabIndex = i;
            break;
        }
    }
    
    if (tabIndex >= 0) {
        // 移除旧的标签页（UI中定义的）
        QString tabText = ui->tabWidget->tabText(tabIndex);
        ui->tabWidget->removeTab(tabIndex);
        // 在相同位置插入新的Widget
        ui->tabWidget->insertTab(tabIndex, m_networkMacWidget, tabText);
    } else {
        // 如果没找到，直接添加新标签页
        ui->tabWidget->addTab(m_networkMacWidget, QString::fromUtf8("网络与MAC"));
    }
    
    // 初始化模块
    m_networkMacWidget->initialize();
}

// 注意：网络与MAC相关的所有功能已移至 NetworkMacWidget 类
// 文件位置：network/networkmacwidget.h 和 network/networkmacwidget.cpp

// ============== 网络修复模块 ==============

void MainWindow::setupNetworkRepairTab()
{
    // 创建网络修复模块Widget
    m_networkRepairWidget = new NetworkRepairWidget(this);
    
    // 在网络与MAC标签页后面添加网络修复标签页
    ui->tabWidget->addTab(m_networkRepairWidget, QString::fromUtf8("网络修复"));
}
