# 网络与MAC功能使用说明

## 功能概述

新增的"网络与MAC"标签页提供以下功能：

1. **配置方案快速切换** - 一键应用预设的网络配置（IP、DNS、MAC）
2. **MAC地址修改** - 通过注册表修改网卡MAC地址
3. **IP地址配置** - 支持静态IP和DHCP两种模式
4. **配置管理** - 支持新增、修改、删除配置方案

## 配置文件说明

配置文件位于程序目录下的 `network_config.json`，包含：

### 网卡配置 (network_adapters)

```json
{
    "id": "realtek_eth",              // 唯一ID
    "name": "Realtek PCIe GbE...",    // 网卡驱动名称（必填，用于自动查找）
    "display_name": "有线网卡(Realtek)", // 显示名称
    "registry_index": "",             // 注册表索引（可留空，自动查找）
    "interface_name": ""              // 网络接口名称（可留空，自动查找）
}
```

**推荐做法**：只需填写 `name`（网卡驱动名称），`registry_index` 和 `interface_name` 留空，程序会自动查找。这样配置文件可以在不同电脑上通用。

### 配置方案 (profiles)

```json
{
    "id": "cgb",                      // 方案唯一ID
    "name": "广发银行",                // 显示名称
    "description": "广发银行网络配置", // 描述
    "adapter_id": "realtek_eth",      // 关联的网卡ID
    "ip_mode": "static",              // static 或 dhcp
    "ip_address": "22.96.1.247",      // IP地址
    "subnet_mask": "255.255.255.0",   // 子网掩码
    "gateway": "22.96.1.1",           // 默认网关
    "dns_primary": "10.2.4.15",       // 首选DNS
    "dns_secondary": "10.2.4.16",     // 备用DNS
    "mac_address": "00E26914D135",    // MAC地址（无冒号格式）
    "change_mac": true                // 是否修改MAC
}
```

## 如何获取网卡名称

1. 运行 `wmic nic get name` 查看系统中的网卡名称
2. 或者点击程序中的"刷新网卡"按钮查看
3. 将网卡名称（如 `Realtek PCIe GbE Family Controller`）填入配置文件的 `name` 字段
4. `registry_index` 和 `interface_name` 可留空，程序会自动查找

## 添加新银行配置

1. 打开 `network_config.json`
2. 在 `profiles` 数组中添加新的配置方案
3. 保存文件后，在程序中点击"重新加载配置"

或者直接在程序中：
1. 填写好配置详情
2. 点击"保存为新方案"

## 安全注意事项

⚠️ **重要提示**：

1. **管理员权限** - 必须以管理员身份运行程序才能修改网络配置和MAC地址
2. **注册表备份** - 程序会在修改MAC前自动备份注册表到 `%AppData%/IPtools/backups/`
3. **谨慎操作** - 修改网络配置可能导致网络中断，请确保了解配置内容
4. **恢复方法** - 如果出现问题，可以点击"恢复原始MAC"或设置DHCP恢复

## MAC地址格式

- 输入格式支持：`00:1A:2B:3C:4D:5E` 或 `00-1A-2B-3C-4D-5E` 或 `001A2B3C4D5E`
- 存储格式为无分隔符的12位十六进制：`001A2B3C4D5E`

## 启用MAC修改功能

某些网卡（特别是无线网卡）默认在设备管理器的"高级"选项中没有修改MAC地址（网络地址）的选项。

点击"**启用MAC修改功能**"按钮，程序会自动添加以下注册表项：

```
[HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\Class\{4d36e972-...}\xxxx\NDI\params\NetworkAddress]
"ParamDesc"="网络地址"
"Type"="edit"
"Default"=""
"LimitText"="12"
"UpperCase"="1"
"Optional"="1"
```

启用后，需要在设备管理器中**禁用再启用网卡**，或**重启电脑**才能生效。

之后可以在网卡属性的"高级"选项卡中找到"网络地址"选项来修改MAC。

## 常见问题

**Q: 修改MAC后没有生效？**
A: 需要禁用再启用网卡，程序会自动执行此操作。如果仍无效，请尝试重启电脑。

**Q: 网卡高级选项中没有"网络地址"？**
A: 点击"启用MAC修改功能"按钮为该网卡添加此选项，然后禁用再启用网卡。

**Q: 提示权限不足？**
A: 请右键点击程序，选择"以管理员身份运行"。

**Q: 配置文件找不到？**
A: 确保 `network_config.json` 放在程序(.exe)同目录下。
