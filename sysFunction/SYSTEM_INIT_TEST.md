# 系统初始化功能测试文档

## 功能概述

根据用户要求，实现了系统上电后按下复位键显示指定格式的系统初始化信息和设备ID的功能。

## 实现的功能

### 1. 系统初始化信息显示
- 上电后显示：`====system init====`
- 显示设备ID：`Device_ID:2025-CIMC-2025400268`
- 显示系统就绪：`====system ready====`

### 2. 设备ID管理
- 设备ID存储在Flash中（地址：0x3000）
- 默认设备ID：`2025-CIMC-2025400268`
- 如果Flash中没有有效ID，自动写入默认ID
- 支持设备ID格式验证（必须以"2025-CIMC-"开头）

### 3. 低耦合设计
- 创建独立的系统初始化模块（system_init.c/h）
- 不修改底层代码和逻辑框架
- 保持应用层和底层的分离
- 易于维护和扩展

## 文件修改清单

### 新增文件
1. `../APP/system_init.h` - 系统初始化模块头文件
2. `../APP/system_init.c` - 系统初始化模块实现文件

### 修改文件
1. `../USER/src/main.c` - 集成系统初始化调用
2. `../APP/sampler_app.c` - 添加静默初始化函数
3. `../APP/sampler_app.h` - 添加静默初始化函数声明
4. `Project.uvprojx` - 添加新文件到项目构建配置

## 核心函数说明

### system_startup_init()
```c
void system_startup_init(void)
```
- 系统启动初始化主函数
- 按要求格式输出系统初始化信息
- 从Flash读取并显示设备ID
- 初始化存储系统并记录日志

### read_device_id_from_flash()
```c
void read_device_id_from_flash(char* device_id, uint16_t max_len)
```
- 从Flash读取设备ID
- 验证ID有效性
- 如果无效则使用默认ID并写入Flash

### write_device_id_to_flash()
```c
void write_device_id_to_flash(const char* device_id)
```
- 将设备ID写入Flash
- 先擦除扇区再写入

### device_id_setting_handler()
```c
void device_id_setting_handler(char* new_id)
```
- 设备ID设置命令处理
- 验证ID格式
- 更新Flash中的设备ID

## 测试步骤

### 1. 编译测试
1. 打开Keil项目
2. 编译项目，确保无编译错误
3. 检查新增文件是否正确包含在项目中

### 2. 功能测试
1. 烧录程序到开发板
2. 按下复位键
3. 通过串口查看输出信息
4. 验证输出格式是否符合要求：
   ```
   ====system init====
   Device_ID:2025-CIMC-2025400268
   ====system ready====
   ```

**注意：** 不应该再看到以下输出：
   ```
   read parameters from flash
   ratio:10.00
   limit:10.00
   ```

### 3. 设备ID测试
1. 首次运行时，Flash中应该写入默认设备ID
2. 后续运行时，应该从Flash读取设备ID
3. 可以通过串口命令测试设备ID修改功能

## 预期输出

正常启动时的串口输出应该**仅**包含：
```
====system init====
Device_ID:2025-CIMC-2025400268
====system ready====
```

**已删除的输出：**
- `read parameters from flash`
- `ratio:10.00`
- `limit:10.00`

## 注意事项

1. 确保Flash操作函数（spi_flash_*）正常工作
2. 确保串口输出函数（my_printf）正常工作
3. 设备ID存储地址（0x3000）不与其他数据冲突
4. 保持原有功能不受影响

## 最新修改记录

### 2025-06-17 修改
1. **删除参数读取输出**：修改`config_read_from_flash()`函数，删除以下输出：
   - `read parameters from flash`
   - `ratio:10.00`
   - `limit:10.00`

2. **修正设备ID显示问题**：
   - 问题：Flash中存储的旧设备ID（`2025-CIMC-001`）覆盖了代码中的初始值
   - 解决：修改`config_read_from_flash()`函数，强制检查并更新Flash中的设备ID
   - 确保设备ID始终显示为`2025-CIMC-2025400268`

### 修改的文件
- `../APP/selftest_app.c` - 删除输出信息，修正设备ID读取逻辑
- `../APP/system_init.c` - 强制更新Flash中的设备ID

## 扩展性设计

1. 设备ID格式可以通过宏定义轻松修改
2. Flash存储地址可以通过宏定义调整
3. 系统初始化流程可以方便地添加新的步骤
4. 日志记录功能已集成，便于调试和维护
