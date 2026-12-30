# 烧录偏移说明

## ESP32-C3

| 文件 | 偏移 | 说明 |
| :--- | :--- | :--- |
| `bootloader-c3.bin` | `0x00000` | 首次/救砖烧录 |
| `partitions-c3.bin` | `0x08000` | 首次/救砖烧录 |
| `boot_app0-c3.bin` | `0x0E000` | 可选：初始化 OTA 标记 |
| `firmware-c3.bin` | `0x10000` | 应用固件；升级设备只刷这个，或网页 OTA |

远程更新 URL：

```text
https://github.com/Jimi229/esp32-c3-adblock/releases/latest/download/firmware-c3.bin
```

## ESP32 (esp32dev)

| 文件 | 偏移 | 说明 |
| :--- | :--- | :--- |
| `bootloader-esp32dev.bin` | `0x1000` | 首次/救砖烧录 |
| `partitions-esp32dev.bin` | `0x8000` | 首次/救砖烧录 |
| `boot_app0-esp32dev.bin` | `0xE000` | 可选：初始化 OTA 标记 |
| `firmware-esp32dev.bin` | `0x10000` | 应用固件；升级设备只刷这个，或网页 OTA |

远程更新 URL：

```text
https://github.com/Jimi229/esp32-c3-adblock/releases/latest/download/firmware-esp32dev.bin
```

## 重要提示

- **首次完整烧录**：建议先 `erase_flash`，再按上表写入。
- **已有设备升级**：优先使用设备内网页 OTA，填入对应平台 URL；本地烧录只刷对应平台 `firmware-*.bin`。
- 本 Release 不含 blocklist / `spiffs.bin`，域名列表在面板手动上传或配置远程自动更新。
- 默认凭据来自 `secrets.example.h`，上线后修改管理员与 OTA 密码，保存在 NVS。
- 长按 BOOT 上电清除 WiFi 配置，不会清除密码；忘记密码建议全擦 Flash。

> （注：部分内容由豆包 AI 生成）