## 固件更新与刷写步骤

本版优化了蓝牙连接延迟，依次优先请求 7.5、11.25 和 15 毫秒的连接间隔，实际值由主机决定。按键按下和松开的默认防抖时间均为 **3 毫秒**。按住左手 MO1 满 3 秒，可在左手主控屏幕查看实际连接间隔和 P 值，松开即恢复原画面。

**升级前请先备份自定义键位和设置。** 重置会清除已保存的设置和蓝牙配对。为使新版默认值生效，请使用同一型号、同一分支固件包，按以下顺序操作。

1. 先将同一个 `settings_reset` 固件分别刷入左手和右手，等两边完成重置。
2. 再将文件名含 `left` 的固件刷入左手，含 `right` 的固件刷入右手。
3. 重启两半，在电脑或手机上移除旧配对，重新配对。恢复自定义设置时，请保留 3 毫秒防抖值。

本版已支持通过蓝牙在 **DYA Studio** 中改键。蓝牙传输较慢，读取配置和保存改动都可能需要较长时间。请等待操作完成后再断开连接。**建议优先用 USB 数据线连接左手主控进行改键。**

## Firmware update and flashing instructions

To reduce Bluetooth latency, the keyboard requests a 7.5 ms connection interval first, then 11.25 ms and 15 ms if needed. The host determines the actual interval. Both press and release debounce default to **3 ms**. Hold MO1 on the left half for 3 seconds to see the negotiated interval and peripheral latency (P) on the left display. Release MO1 to return to the normal screen.

**Back up your custom keymap and settings first.** Resetting clears saved settings and Bluetooth pairings. To apply the new defaults, use one firmware package for your model and branch and follow these steps in order.

1. Flash the same `settings_reset` firmware to each half. Wait for both resets to finish.
2. Flash the file containing `left` to the left half and the file containing `right` to the right half.
3. Restart both halves, forget the old pairing on your computer or phone, and pair again. Keep debounce at 3 ms when restoring custom settings.

You can now remap keys over Bluetooth in **DYA Studio**. Bluetooth transfers are slower, so loading and saving settings can take longer. Wait for each operation to finish before disconnecting. **For faster editing, connect the left half via a USB data cable.**

---

## DYA Studio 蓝牙改键

1. 将键盘与电脑配对，选择蓝牙输出，再打开 [DYA Studio](https://studio.dya.cormoran.works/) 选择 Bluetooth。USB 和蓝牙均无需解锁。
2. 左手主控切换到蓝牙输出时会广播 60 秒。如搜索不到键盘，按住左手 L1，再按 **D** 重新广播 60 秒。广播结束后仍可继续当前连接。此键位替代了 L1 上原先透传的 D。
3. 蓝牙改键时，固件会拒绝 Studio 的通道切换请求，网页可能显示切换失败。如需通过页面切换，请先使用 USB 输出并通过 USB 连接 Studio。实体切换键仍可使用，切换前请保存改动。

请仅连接可信设备。60 秒只限制广播时间，不会锁定改键权限。

---

# 防抖时间调整

**更新时间：2026/12/22**

防抖默认值为 **3 ms**，可在 **1–20 ms** 范围内调整。**数值越小，按键响应延迟越低，但对键盘轴体的机械性能要求越高**：如果轴体回弹或触点不稳定，过小的防抖值容易出现双击、连击或断触，需要适当调大；如果轴体品质较好，可以尝试 1–3 ms。修改后会掉电保存，并自动同步到左右两半。

### 按键调整（L1 层）

- 按住层 1 切换键 `&mo 1`；
- 在 L1 层，基础层底行 **Ctrl** 位置（左起第 2 个键）为 `Debounce -`，每按一次减 1 ms；
- 基础层底行 **Win** 位置（左起第 3 个键）为 `Debounce +`，每按一次加 1 ms；
- 到达 1 ms 或 20 ms 后不再变化。DYA Studio 键位编辑器的“其他/Misc”分类中也能看到 `Debounce -` 和 `Debounce +`。

### 通过 DYA Studio 调整

1. 刷入包含本功能的固件并连接键盘（USB 或蓝牙）。
2. 打开 DYA Studio，进入左侧 **Settings** 页面。
3. 在 Power Management 下方点击展开 **Advanced Settings**。
4. 点击 `debounce` 分组展开，修改 `ms` 的数值（1–20）；输入后先写入运行内存。
5. 点击 `debounce` 分组右上角的 **Save** 保存到键盘 flash；**Discard** 撤销未保存修改，**Reset** 恢复默认 3 ms。
6. 如果列表为空，点击 Advanced Settings 右上角的 **Reload**；如果仍看不到 `debounce`，请确认已刷入最新固件（固件需注册 `debounce` 自定义子系统）。

> `debounce` 分组中可以切换 Central / Peripheral 来源；修改 Central 或使用按键会自动同步到另一侧，单独修改 Peripheral 只影响副手半边。

DYA Studio 使用网址：https://studio.dya.cormoran.works/

---

# Sofle

- [中文](README.md)
- [English](README_EN.md)

## 更新列表

- 2024/12/21
  1. 增加zmk-studio支持（只需要刷新左手即可使用）。
- 2024/10/24
  1. 修改供电模式，功耗降低。
  2. 修正RGB供电自动关闭的功能。
- 2025/3/30 增加睡眠进入时间1小时  增加防抖时间 优化睡眠后功耗 
- 2025/8/22
  1. 更新了soft off。当您同时按下 Q、S 和 Z 键并按住 2 秒钟时，键盘将进入深度睡眠状态，无法通过按键唤醒。携带外出时可以使用此功能。激活方式为按一次复位开关。
  2. 这个月，我还更新了矮轴版本sofle和corne的外壳。框架和底板加厚了，复位开关的开口也进行了调整，可以轻松按下复位开关。目前，我们仍在构思如何设计带有倾斜支架的外壳。如果您仔细检查过 PCB，您会注意到有用于扩展 IO 的预留接口。不知道有没有人能够使用它们，我会尝试一下！
  3. 右侧键盘屏幕上的GIF动画被移除，这将显著降低右侧键盘的功耗。

-2026/6/22 键盘支持DYA STUDIO改键了中文用户联系店主索取中文版DYA STUDIO安装包。这个上位机软件改键比ZMK studio更好用。

> 请更新最新的固件。
>

## DYA Studio 运行时功能（main 分支）

本分支升级到 ZMK 4.1 DYA 固件栈，并启用以下可在 DYA Studio 中在线编辑的功能（仅需刷左手/中央侧）：

- **Combos（组合键）**：组合键可按槽位在线配置，支持超时、按层生效等。
- **Macros（宏）**：在 Studio 中创建/编辑宏，然后在键位图中绑定 `&rmacro <槽位>`。
- **Tap dance（点按舞蹈）**：在 Studio 中配置单击/双击/三击行为，然后绑定 `&rtd <ID>`。

相关配置位于 `boards/shields/eyelash_sofle/eyelash_sofle_left.conf`，模块在 `config/west.yml` 中声明。

## 联系我

如需3D打印的模型文件或者键盘有任何异常和故障，请联系380465425@qq.com

## Sofle键位图

![Sofle键位图](keymap-drawer/eyelash_sofle.svg)
