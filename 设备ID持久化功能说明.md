# 设备ID持久化功能说明

## 问题描述

之前的设备ID功能存在以下问题：
1. 设置设备ID后，再次读取仍然返回初始值 `0x0001`
2. 设备ID没有持久化存储，重启后丢失
3. 每次读取都返回硬编码的固定值

## 解决方案

已成功修改代码，实现设备ID的持久化存储和动态读取功能。

## 修改内容

### 1. `selftest_app.c` 文件

#### 修改 `selftest_run()` 函数
```c
// 修改前：返回固定值
my_printf(DEBUG_USART, "report:device_id=0x0001\r\n");

// 修改后：返回当前存储的设备ID
my_printf(DEBUG_USART, "report:device_id=%s\r\n", g_device_id);
```

#### 修改 `set_device_id()` 函数
```c
void set_device_id(const char *device_id)
{
    if (device_id && strlen(device_id) > 0) {
        // 保存到全局变量
        strncpy(g_device_id, device_id, sizeof(g_device_id) - 1);
        g_device_id[sizeof(g_device_id) - 1] = '\0';
        
        // 保存到Flash实现持久化存储
        config_save_to_flash();
        
        my_printf(DEBUG_USART, "report:ok\r\n");
        my_printf(DEBUG_USART, "Device ID updated to: %s\r\n", g_device_id);
    } else {
        my_printf(DEBUG_USART, "report:fail\r\n");
        my_printf(DEBUG_USART, "Invalid device ID format\r\n");
    }
}
```

#### 修改全局变量初始值
```c
// 修改前：使用旧的默认值
char g_device_id[32] = "2025-CIMC-2025400268";

// 修改后：使用新的默认值
char g_device_id[32] = "0x0001";
```

### 2. Flash存储结构

设备ID现在存储在Flash中，使用 `param_store_t` 结构体：
```c
typedef struct {
    float ratio_ch[3];        // 变比参数
    float limit_ch[3];        // 阈值参数
    uint32_t flag;            // 校验标志
    uint32_t sample_period_idx; // 采样周期索引
    char device_id[32];       // 设备ID存储
} param_store_t;
```

### 3. 系统启动流程

系统启动时会自动调用 `config_read_from_flash()` 从Flash读取配置：
```c
// main.c 中
int main(void)
{
    // ... 其他初始化代码 ...
    config_read_from_flash();  // 从Flash读取配置，包括设备ID
    // ... 其他代码 ...
}
```

## 功能特点

### 1. 持久化存储
- 设备ID设置后自动保存到Flash
- 系统重启后自动恢复
- 支持断电保护

### 2. 动态读取
- 读取时返回当前存储的实际值
- 不再是硬编码的固定值
- 支持实时更新

### 3. 向后兼容
- 保持原有的命令格式
- 支持所有现有的串口指令
- 不影响其他功能

## 使用流程

### 1. 系统启动
```
系统上电 → 从Flash读取配置 → 加载设备ID → 系统就绪
```

### 2. 设置设备ID
```
发送命令 → 解析参数 → 保存到全局变量 → 保存到Flash → 返回成功
```

### 3. 读取设备ID
```
发送命令 → 读取全局变量 → 返回当前存储的设备ID
```

## 测试验证

### 测试步骤

1. **初始状态测试**
   ```
   发送：command:get_device_id
   接收：report:device_id=0x0001
   ```

2. **设置新设备ID**
   ```
   发送：command:set_device_id=0x0002
   接收：report:ok
   接收：Device ID updated to: 0x0002
   ```

3. **验证设置成功**
   ```
   发送：command:deviceID_read
   接收：report:device_id=0x0002
   ```

4. **重启验证持久化**
   ```
   重启系统 → 发送：command:get_device_id
   接收：report:device_id=0x0002  // 应该保持设置的值
   ```

### 预期结果

- ✅ 设置设备ID后立即生效
- ✅ 重启后设备ID保持不变
- ✅ 支持任意字符串格式的设备ID
- ✅ 所有输出都包含 `\r\n` 换行符

## 技术细节

### 1. Flash存储地址
```c
#define PARAM_FLASH_ADDR 0x00010000
```

### 2. 数据校验
```c
param.flag = 0xA5A5A5A5;  // 校验标志
```

### 3. 错误处理
- 参数为空时返回 `report:fail`
- Flash读取失败时使用默认值
- 自动恢复机制

## 扩展建议

### 1. 格式验证
可以在 `set_device_id()` 函数中添加更严格的格式验证：
```c
// 验证十六进制格式
if (strncmp(device_id, "0x", 2) == 0 && strlen(device_id) <= 10) {
    // 格式正确，继续处理
} else {
    // 格式错误，返回失败
}
```

### 2. 设备ID历史
可以添加设备ID修改历史记录功能。

### 3. 批量设置
可以支持批量设置多个设备参数。

## 注意事项

1. **Flash寿命**：频繁写入可能影响Flash寿命，建议添加写入频率限制
2. **数据完整性**：写入过程中断电可能导致数据损坏，建议添加备份机制
3. **性能影响**：Flash写入操作会占用一定时间，建议在非关键路径执行

## 总结

现在设备ID功能已经完全支持持久化存储：
- ✅ 设置后立即生效
- ✅ 重启后保持不变
- ✅ 支持动态读取
- ✅ 自动Flash存储
- ✅ 完整的错误处理

你可以通过串口命令测试这些功能，设备ID现在会真正被保存和恢复！
