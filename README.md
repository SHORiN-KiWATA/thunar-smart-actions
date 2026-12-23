# thunar-smart-actions

> <sub>本文档由 Anthropic 的 Claude Opus 5.6 生成。</sub>

这是文件管理器 Thunar 的一个插件，可以往右键菜单里加自己的操作，并且只在用得上的时候显示。例如剪贴板里有图片时才显示 `粘贴图片`，安装了 VSCode 时才显示 `在此处打开 VSCode`。Thunar 自带的「自定义动作」只能按文件的类型决定是否显示，不能看剪贴板里有什么，也不能看程序是否安装。

## 安装

在 Arch Linux 上可以从 AUR 安装：

```bash
yay -S thunar-smart-actions-git
```

在其他发行版上需要自己编译。先安装 Thunar 的开发文件、`pkg-config` 和 C 编译器，然后下载这个仓库，在仓库的目录里运行：

```bash
make
sudo make install
```

安装后需要重新启动 Thunar：运行 `thunar -q` 退出后台的 Thunar，再重新打开即可。

如果想卸载从 AUR 安装的插件，运行 `yay -Rns thunar-smart-actions-git` 即可。如果是自己编译安装的，在仓库的目录里运行 `sudo make uninstall`。

## 添加一个操作

`~/.config/Thunar/actions/` 里的每个可执行文件是菜单里的一项，文件名就是菜单上显示的文字。开头的「数字-」用来排序，不会显示；如果超过 9 个，需要从 `01-` 开始写，否则 `10-` 会排在 `2-` 前面。例如新建文件 `1-粘贴图片`：

```sh
#!/bin/sh
# Clipboard: image/png
wl-paste -t image/png >"$1/img_$(date +%Y-%m-%d_%H-%M-%S).png"
```

然后运行 `chmod +x` 给它执行权限。不需要重新启动 Thunar，下一次打开右键菜单就会显示。

什么时候显示写在文件开头的注释里，每一行都可以不写：

| 注释 | 作用 |
|---|---|
| `# Show-On: background folder` | 在哪里点右键时显示：`background` 是文件夹里的空白处，`folder` 是选中的文件夹。没有写时只在空白处显示 |
| `# Clipboard: image/` | 剪贴板里有这种类型的内容时才显示。写类型的开头即可，例如 `text/uri-list` 是复制的文件 |
| `# Needs: code` | 安装了这个程序时才显示 |

在空白处点击时，脚本的参数是当前文件夹；在文件夹上点击时，参数是选中的每一个文件夹。

## 设置快捷键

快捷键写在 `~/.config/Thunar/accels.scm` 里，名字是 `SmartActions::` 加上文件名。修改之前需要先运行 `thunar -q` 退出 Thunar，否则修改可能会被覆盖。

```scheme
(gtk_accel_path "<Actions>/ThunarActions/SmartActions::1-粘贴图片" "<Primary><Alt>v")
```

不满足显示条件时，快捷键也没有作用。

## 许可证

这个插件以 [GPL-3.0-or-later](LICENSE) 许可证发布。
