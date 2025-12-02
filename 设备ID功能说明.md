# 设备ID功能说明

## 功能概述

已成功修改设备ID功能，实现了以下要求：

1. **获取设备ID**：收到 `command:get_device_id` 或 `command:deviceID_read` 后，串口回复 `report:device_id=0x0001`
2. **设置设备ID**：收到 `command:set_device_id=0x0001` 后，修改设备ID并通过串口上报 `report:ok`

## 修改的文件

### 1. `sysFunction/selftest_app.c`
- 修改了 `selftest_run()` 函数，现在返回 `report:device_id=0x0001`
- 新增了 `set_device_id()` 函数，用于设置新的设备ID

### 2. `sysFunction/selftest_app.h`
- 添加了 `set_device_id()` 函数声明

### 3. `sysFunction/usart_app.c`
- 在 `uart_task()` 函数中添加了对 `command:set_device_id=` 命令的处理
- 调用 `set_device_id()` 函数来设置设备ID

## 功能实现细节

### 获取设备ID命令
```c
// 支持两种命令格式
command:get_device_id 
command:deviceID_read

// 串口回复
report:device_id=0x0001
```

### 设置设备ID命令
```c
// 命令格式
command:set_device_id=0x0001

// 成功时串口回复
report:ok

// 失败时串口回复
report:fail
```

## 代码结构

### 主要函数

1. **`selftest_run()`** - 获取设备ID
   - 返回固定的设备ID：`0x0001`
   - 通过串口输出：`report:device_id=0x0001`

2. **`set_device_id(const char *device_id)`** - 设置设备ID
   - 参数：新的设备ID字符串
   - 功能：验证并保存设备ID到全局变量
   - 输出：成功时 `report:ok`，失败时 `report:fail`

### 命令处理流程

1. **获取设备ID**：
   ```
   串口接收 → uart_task() → selftest_run() → 输出设备ID
   ```

2. **设置设备ID**：
   ```
   串口接收 → uart_task() → 解析命令 → set_device_id() → 保存并回复
   ```

## 使用示例

### 测试命令序列

1. **获取当前设备ID**：
   ```
   发送：command:get_device_id
   接收：report:device_id=0x0001
   ```

2. **设置新设备ID**：
   ```
   发送：command:set_device_id=0x0002
   接收：report:ok
   ```

3. **再次获取设备ID**：
   ```
   发送：command:deviceID_read
   接收：report:device_id=0x0001
   ```

## 注意事项

1. **设备ID格式**：目前返回固定的 `0x0001`，可以根据需要修改为动态值
2. **持久化存储**：设备ID设置后保存到全局变量，如需持久化到Flash可取消注释相关代码
3. **验证逻辑**：可以在 `set_device_id()` 函数中添加更严格的格式验证
4. **错误处理**：命令格式错误或参数为空时会返回 `report:fail`

## 扩展建议

1. **动态设备ID**：可以修改 `selftest_run()` 函数，返回当前存储的设备ID而不是固定值
2. **Flash持久化**：取消注释 `config_save_to_flash()` 调用，实现设备ID的持久化存储
3. **格式验证**：在 `set_device_id()` 中添加十六进制格式验证
4. **状态查询**：可以添加查询当前设备ID是否已修改的功能

## 测试验证

建议按以下步骤测试功能：

1. 发送 `command:get_device_id` 验证返回格式
2. 发送 `command:deviceID_read` 验证别名命令
3. 发送 `command:set_device_id=0x0001` 验证设置功能
4. 发送无效命令验证错误处理
5. 验证所有输出都包含 `\r\n` 换行符
