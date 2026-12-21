# 陈勇昌 · 项目记录

这是个人项目展示页的源码仓库，不是 STM32 代码仓库。

- 网站：https://yunshengcyc-coder.github.io/
- 水位控制器页面：https://yunshengcyc-coder.github.io/water-level-controller/
- 水温闭环页面：https://yunshengcyc-coder.github.io/water-temperature-control/

## 代码和项目仓库

- STM32 水温代码（完整 Keil 工程、固件、实测数据）：https://github.com/yunshengcyc-coder/stm32-water-temperature-control
- 水位控制器资料（原理图、BOM、照片）：https://github.com/yunshengcyc-coder/water-level-controller

## 这个仓库里有什么

```text
index.html                       首页
water-level-controller/          水位控制器页面
water-temperature-control/       水温闭环页面
assets/css/style.css             页面样式
assets/js/main.js                图片放大
assets/img/                      页面用到的照片、原理图、图表
assets/media/                    水温测试视频（24 s 节选）
README.md
robots.txt
sitemap.xml
```

## 本地预览

直接打开 `index.html`，或：

```powershell
python -m http.server 8000
# http://localhost:8000/
```

## 发布

GitHub Pages 从 `main` 分支根目录发布。修改后提交并推送到 `main` 即可。

页面是纯静态 HTML/CSS/JS，没有外部字体、统计脚本或追踪代码。

---

© 2026 陈勇昌
