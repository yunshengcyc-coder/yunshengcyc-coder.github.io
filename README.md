# 陈勇昌 · 硬件与嵌入式控制作品集

海南大学自动化专业 2024 级本科在读。这个仓库是两个独立完成项目的完整展示：

- **水位控制器**（NE555 + 光耦隔离继电器模块）
  - 项目页：https://yunshengcyc-coder.github.io/water-level-controller/
- **水温闭环控制系统**（STM32F103C8T6 + 前馈/PID + 10 s 时间比例）
  - 项目页：https://yunshengcyc-coder.github.io/water-temperature-control/
- **作品集首页**：https://yunshengcyc-coder.github.io/

## 项目速览

| 项目 | 时间 | 核心 | 关键点 |
| --- | --- | --- | --- |
| 水位控制器 | 2026.05–2026.06 | NE555DR、三探针、光耦隔离继电器模块 | 2 脚置位 / 6 脚复位，A–B 探针间距形成回差；5 个水位状态实拍验证 |
| 水温闭环控制系统 | 2026.10–2026.11 | STM32F103C8T6、DS18B20、前馈 + PID、100×100 mm PCB | 1 L 水 40→60 ℃ 阶跃；2615 条串口数据；实测 5 min 波动 1.4 ℃、末段 65 s 0.2 ℃ |

## 目录结构

```text
.
├── index.html                          # 作品集首页
├── water-level-controller/
│   └── index.html                      # 水位控制器项目页
├── water-temperature-control/
│   └── index.html                      # 水温闭环项目页
├── assets/
│   ├── css/style.css                   # 全站样式（无外部依赖）
│   ├── js/main.js                      # 图片放大、复制链接、回到顶部
│   ├── img/                            # 图表、实拍照片、EDA 截图
│   ├── media/                          # 测试视频（24 s 节选）与封面
│   └── files/                          # 固件、实测数据、BOM
├── .nojekyll                           # 关闭 Jekyll，按静态文件发布
├── robots.txt
└── sitemap.xml
```

## 数据与表述说明

- **水温项目**：`assets/files/data/water-temp-test.csv` 是 1 s/条的原始串口记录，共 2615 条，其中 1924 条有效、691 条无效（26.4%）。
  - 40 ℃ 段峰值 40.6 ℃（超调 0.6 ℃），最后 5 min 范围 40.1–40.6 ℃。
  - 60 ℃ 段峰值 60.7 ℃（超调 0.7 ℃），最后 5 min 范围 59.3–60.7 ℃（1.4 ℃ 峰峰值）；末段 65 s 为 59.3–59.5 ℃（0.2 ℃ 峰峰值），末段偏差约 −0.6 ℃。
  - 页面没有把“最后 65 s 的 0.2 ℃”写成“5 min 稳态 0.2 ℃”。0.2 ℃ 的发挥指标未完全达到，原因（继电器 10 s 量化、探头滞后、无搅拌热分层、积分偏保守）写在项目页里。
- **水位项目**：检测部分 EDA 原理图里 R8 / R3 标注为 100K / 10K，但按 5 V 供电和 NE555 2/3 Vcc 阈值，100 kΩ 串联 + 10 kΩ 下拉只能分到约 0.45 V，无法触发；实际板子按 R8 = 10 kΩ、R3 = 100 kΩ 焊接，高水位时 THRES 约 4.55 V。项目页、BOM 均按实物值说明，并保留原图作为工程记录。
- 水位功能测试为 5 V 面包板 + LED 模拟负载的记录；没有用真实 220 V 水泵做寿命测试。
- 所有页面均为静态 HTML/CSS/JS，没有外部字体、统计脚本或追踪器。

## 本地预览

直接打开 `index.html` 即可；或在本目录运行：

```powershell
# 任选其一
python -m http.server 8000
# 然后访问 http://localhost:8000/
```

## 发布

仓库已按 GitHub Pages 用户站点配置：`main` 分支根目录发布，访问地址为
`https://yunshengcyc-coder.github.io/`。

更新内容后，在仓库根目录提交并推送到 `main`：

```bash
git add .
git commit -m "Update portfolio"
git push origin main
```

## 资料索引

- 水位 BOM：`assets/files/data/water-level-bom.csv`
- 水温 BOM：`assets/files/data/water-temp-bom.csv`
- 水温实测数据：`assets/files/data/water-temp-test.csv`
- 水温固件：`assets/files/water-temp-firmware.zip`（含 `user_app.c` / `user_app.h`）
- 水位检测原理图：`assets/img/level-sensing-schematic.png`
- 水位继电器模块原理图：`assets/img/level-relay-schematic.png`
- 水温 PCB 布线 / 3D / 原理图：`assets/img/water-temp-pcb-layout.png`、`water-temp-pcb-3d.png`、`water-temp-schematic.png`
- 水温测试视频（24 s 节选）：`assets/media/water-temp-demo.mp4`

---

© 2026 陈勇昌 · 内容与实测数据来自本人项目记录；页面为静态站点，无第三方追踪。
