# WingGifEditor2 编码规范 / Coding guidelines

## 范围 / Scope

- 先检查工作区，保留无关的暂存、未暂存和未跟踪内容。只改任务涉及的文件和代码段，避免全仓重排、批量格式化及无关重命名。
  Check the working tree first. Preserve unrelated staged, unstaged and untracked work. Limit changes to relevant files and hunks. Avoid repository-wide reorganization, formatting and unrelated renames.
- 目录和构建目标以根目录 `CMakeLists.txt` 为准。新增源文件放在相应分组，沿用现有目标。修改第三方代码前检查子模块状态、许可和本地改动。保留已有版权头，不编辑构建目录中的生成文件。
  Use the root `CMakeLists.txt` as the source of truth for targets and source groups. Add files to the appropriate group in the existing target. Check submodule status, licenses and local changes before editing dependencies. Preserve copyright notices and leave generated build files alone.
- 项目规范在同一文件内维护中英双语。示例和验证命令须与本仓库的实际配置一致。
  Maintain both languages in the same guidelines file. Keep examples and verification commands consistent with this repository.

## 代码组织 / Source layout

| 目录 / Directory | 职责 / Responsibility |
| --- | --- |
| `src/class/file` | GIF 编解码、帧存储、剪贴板及图像算法 / GIF codecs, frame storage, clipboard and image algorithms |
| `src/class/application`, `src/class/settings`, `src/class/util` | 应用生命周期、设置、主题及公共工具 / Application lifecycle, settings, themes and utilities |
| `src/model` | 文档数据、帧模型与播放调度 / Document state, frame model and playback scheduling |
| `src/command` | 可撤销编辑命令 / Undoable editing commands |
| `src/control` | 画布、帧列表、侧栏和通用控件 / Canvas, frame gallery, sidebar and reusable widgets |
| `src/dialog`, `src/settings`, `src/widgetframe` | 主窗口协调、对话框、设置界面及窗口装饰 / Main-window coordination, dialogs, settings UI and window decorations |
| `tests`, `packaging`, `.github/workflows` | 回归测试、打包与持续集成 / Regression tests, packaging and CI |

## C++ 与格式 / C++ and formatting

- 遵循 C++17 和根目录 `.clang-format`。使用四空格、80 列、同行左花括号和 `QObject *object`、`const QString &text` 写法。新增控制流使用花括号，函数定义之间空一行。
  Follow C++17 and the root `.clang-format`. Use four spaces, 80 columns, attached braces, `QObject *object` and `const QString &text`. Brace new control-flow bodies and separate function definitions with one blank line.
- 文件名小写。类型与枚举值使用 PascalCase，函数、参数及局部变量使用 camelCase。私有成员及信号沿用所属类的命名，保留现有 `_editor`、`m_ribbon`、`on_*` 和 Qt 自动连接约定。避免在同一类中另起一套命名规则。
  Use lowercase filenames, PascalCase for types and enumerators, and camelCase for functions, arguments and locals. Match the surrounding class for members and signals. Preserve conventions such as `_editor`, `m_ribbon`, `on_*` and Qt auto-connect names.
- 新头文件使用 `FILENAME_H` 保护宏，直接包含所需声明，循环依赖用前置声明。实现文件首先包含对应头文件。独立类的非内联实现放在同名源文件中。沿用相邻文件的许可声明。
  Use `FILENAME_H` guards and self-contained headers. Forward-declare types to break include cycles. Include the matching header first in each implementation. Put out-of-line class definitions in the matching source file. Follow nearby license notices.
- 优先具名函数和类型安全的信号槽连接。仅用简短、有明确上下文的 lambda 绑定局部参数或转接一次性回调。重复查询保存为局部变量，只读遍历避免隐式分离。
  Prefer named functions and typed signal connections. Reserve brief, context-bound lambdas for local captures or one-off adapters. Cache repeated queries locally and avoid detaching implicitly shared containers on read.
- 使用 `nullptr`、`override`、适当的 `explicit` 及 const。QObject 派生对象按指针传递，父对象参数放在最后。内部不变量使用 `Q_ASSERT`，外部输入、文件读写和异步失败保留运行时检查。
  Use `nullptr`, `override`, appropriate `explicit` and const. Pass QObject-derived objects by pointer, with parent arguments last. Assert internal invariants and handle input, I/O and asynchronous failures at runtime.

## 编辑与界面 / Editing and UI

- 沿用 `GifContentModel` 的文档生命周期和主窗口的 `QUndoStack`。模型结构变动配对 begin/end 通知。批量操作整体撤销，失败时避免只修改部分帧。
  Reuse the document lifecycle in `GifContentModel` and the main window's `QUndoStack`. Pair begin/end notifications for structural changes. Undo batch operations atomically and avoid partial changes on failure.
- 保持懒加载。列表和选区操作只读取所需元数据。画布、缩略图、播放和导出按需获取图像，缓存设置容量上限。禁止仅为刷新列表而解码或合成整部动画。
  Keep loading lazy. Use metadata for list and selection operations. Load images on demand for canvas, thumbnails, playback and export. Bound caches. Never decode or composite the entire animation just to refresh a list.
- 窗口协调放在主窗口，交互放在控件，图像算法与 UI 分离。沿用 Ribbon 编辑状态、ActionSidebar、现有对话框及原生标题栏设置。遵循 QObject 父子所有权，GUI 操作留在 GUI 线程。
  Keep coordination in the main window, interaction in widgets and image algorithms independent of UI. Reuse Ribbon editing state, ActionSidebar, dialog helpers and the native title-bar setting. Follow QObject ownership and keep GUI operations on the GUI thread.
- 使用自然英文原文、正确的 `tr()` 上下文和现有图标资源。同步维护 `lang` 下简繁中文翻译，保留占位符及快捷键。短按钮、标签和提示省略句末句号。编辑源 `.ui` 和 `.qrc`。
  Use natural English, the appropriate `tr()` context and existing icon resources. Update both Chinese catalogs under `lang`, preserving placeholders and shortcuts. Omit final periods on short labels, buttons and tips. Edit source `.ui` and `.qrc` files.

## 构建与验证 / Build and validation

使用 CMake 3.20+、Qt 6.10+ 和源码外构建。优先复用兼容的构建目录。按需检查 `WINGGIF_USE_FRAMELESS` 开关的两种配置。
Use CMake 3.20+, Qt 6.10+ and an out-of-source build. Reuse a compatible build directory when available. Check both values of `WINGGIF_USE_FRAMELESS` when relevant.

```sh
cmake -S . -B build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DWINGGIF_BUILD_TESTS=ON
cmake --build build/debug
ctest --test-dir build/debug --output-on-failure
git diff --check
```

- 编辑链路变更覆盖帧顺序、延时、选区、撤销重做和导出回读。涉及性能时记录样例和测量条件。打包变更同步检查矩阵、生成脚本及工作流引用。
  For editing changes, cover frame order, delays, selection, undo/redo and export round trips. Document performance samples and measurement conditions. For packaging changes, check the matrix, generation scripts and workflow references together.
- 修复警告根因。区分编译、自动化测试、离屏验证和真实桌面验证，说明未覆盖的平台及阻碍。
  Fix warning causes. Distinguish compilation, automated tests, offscreen checks and real desktop verification. Report untested platforms and blockers.
