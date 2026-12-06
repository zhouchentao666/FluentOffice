# FluentOffice

类似 WPS 的 Fluent 风格多标签办公程序骨架（C++ / Qt 6 Widgets / CMake）。

- 参考项目：[PyQt-Fluent-Widgets](../PyQt-Fluent-Widgets-master)（GPLv3）
- **不依赖任何第三方控件库**：需要的部分直接拷贝进本目录
  - qss：`assets/qss/{light,dark}/`（拷自 `_rc/qss/`，零修改）
  - 图标：`assets/icons/`（拷自 `_rc/images/icons/`，按需挑选）
  - 配色/绘制参数：控件为 C++ 手写自绘，参数与原库一致

## 构建

双击 `build_and_run.bat`，或手动：

```bat
set PATH=C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;C:\Qt\6.12.0\mingw_64\bin;%PATH%
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=C:\Qt\6.12.0\mingw_64
cmake --build build
build\FluentOffice.exe
```

调试参数：`--tabs=N` 预开 N 个文档标签；`--screenshot[=path]` 启动即截图退出；
`--debug-mdmode=visual|source|read` 切 Markdown 页模式；`--debug-mdcmd=bold|heading|list|quote|code|ruler|table|roundtrip`
对 Markdown 页执行一条格式命令（回归冒烟测试）。

## 结构

```
app/
├─ CMakeLists.txt / assets.qrc / build_and_run.bat
├─ assets/                     # 按需拷贝的资源（qss + svg 图标）
└─ src/
   ├─ main.cpp                 # 入口（全局 qss 加载、调试参数）
   ├─ app/theme.{h,cpp}        # 亮/暗主题、主题色 #009faa、qss 变量替换(--ThemeColorXxx)
   ├─ components/
   │   ├─ fluent_icon.{h,cpp}  # Fluent 图标（QSvgRenderer 渲染黑白两套 SVG）
   │   ├─ tab_bar.{h,cpp}      # ★ 多标签栏 TabBar/TabItem（自绘，拖动换位/关闭/新建）
   │   ├─ buttons.{h,cpp}      # PushButton / PrimaryPushButton / ToolButton
   │   ├─ search_line_edit.{h,cpp}
   │   └─ card_widget.{h,cpp}  # 可点击卡片
   ├─ pages/
   │   ├─ home_page.{h,cpp}    # ★ WPS 风格主页（搜索/新建/最近）
   │   ├─ text_editor_page.{h,cpp} # 记事本式文本编辑（菜单栏 文件/编辑/格式/查看/帮助）
   │   ├─ markdown_page.{h,cpp}# ★ Markdown 编辑（参考 Typedown：菜单栏 + 可视/源码/阅读）
   │   └─ document_page.{h,cpp}# 文档占位页
   └─ main_window.{h,cpp}      # WPS 式外壳（顶栏 + TabBar + QStackedWidget）
```

## 关键约定

**类名必须与 qss 选择器一致**，拷来的 qss 才能直接命中：
- qss 里的 `PushButton` / `ToolButton` / `TabBar` / `LineEdit` / `TransparentToolButton`
  对应 `src/components/` 下同名类（Qt 样式表按类名及继承链匹配）。

**新增图标**：从 `PyQt-Fluent-Widgets-master\qfluentwidgets\_rc\images\icons\` 拷贝
`Name_black.svg` + `Name_white.svg` 到 `assets/icons/`，在 `assets.qrc` 加一行
（`alias` 用文件名），在 `fluent_icon.cpp` 的 `names` 表里注册。

**新增 qss**：拷贝对应文件到 `assets/qss/light|dark/`，在 `assets.qrc` 注册，
并把文件名加进 `theme.cpp` 的 `applyApplicationStyleSheet` 列表。
qss 中的 `--ThemeColorPrimary/--ThemeColorDark1-3/--ThemeColorLight1-3/--FontFamilies`
由 `Theme::renderQss` 在加载时替换。

## 已实现 / 待办

- [x] 多标签：新建（+）、关闭、切换、拖动换位、首页固定不可关
- [x] 主页：搜索框、新建文档/表格/演示/便签、最近打开列表
- [x] 亮/暗主题自适应（跟随系统）
- [x] 无边框窗口 + 自绘标题栏（WPS 式标签栏嵌标题栏）
- [x] 文本编辑页（记事本式：打开/保存/查找替换/打印）与真实最近文件（MRU 持久化）
- [x] 显示行号 / 自动换行（查看、格式菜单；设置持久化，跨标签/跨会话生效）
- [x] 最近文件点击真实打开（同文件只切换标签不重复开）；修复点击闪退（延迟删除重建列表）
- [x] 主页 Fluent 平滑滚动（SmoothScrollArea：细圆角滚动条 + 滚轮平滑，无横向滚动栏）
- [x] 设置对话框真正打开并生效：主题（跟随系统/亮/暗）+ 主题色（色板），即时生效并持久化
- [x] Markdown 编辑页（参考 Typedown-main）：顶部菜单栏（文件/编辑/段落/格式/查看/帮助），
      可视所见即所得编辑（QTextDocument 双向 Markdown 转换）+ 源码高亮 + 阅读模式 + 大纲侧栏；
      标题 H1–H6、列表/任务列表、引用、代码块、表格、分割线、加粗/斜体/删除线/行内码/链接/图片，
      快捷键 Ctrl+B/I、Ctrl+1~6、F8/F9/F10 切换模式
- [x] PDF 阅读编辑页（参考 SweetPDF-main / PDF4QT）：MuPDF 纯 C++ 进程内引擎
      （app/3rdparty/mupdf，无 Python、无子进程，单页毫秒级渲染，工作线程异步 + LRU 位图缓存）；
      连续滚动（滚动即渲染）、适应宽度/缩放/跳页、搜索高亮、页旋转/删除/插入空白页、
      框选高亮注释、插入文字注释；打开即复制工作副本，保存写回
- [ ] 全局搜索、设置页扩展

### 调试/回归参数

`--tabs=N` 预开 N 个标签；`--open=path` 打开文件；`--click-recent=N`
模拟点击主页第 N 个最近文件（验证真实打开且不闪退）；
`--screenshot[=path]` 启动即截图退出。
示例：`FluentOffice.exe --click-recent=0 --screenshot=shot.png`
