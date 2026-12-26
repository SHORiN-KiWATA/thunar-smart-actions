# thunar-smart-actions

剪切、复制等操作使用跟随文字颜色的单色图标。「打开方式」保留程序原图标，缺失时按用途补上单色图标。
菜单图标随字号等比例缩放。在 96 DPI 下，11 pt 对应 13 px，最终尺寸四舍五入到整数逻辑像素。

安装后，Thunar 会按文件类型、剪贴板内容和已安装的工具显示右键菜单。插件在 Thunar 进程内开启菜单图标，在 Niri 下隐藏「设为壁纸」。其他程序的 GTK 设置不受影响。

## 内置操作

| 操作 | 显示条件 |
|---|---|
| 粘贴为图片 | Wayland 下复制了可解码的图片、图片文件、路径、文件 URI、Base64、SVG 或含图片的 HTML 和 QQ 富文本 |
| 粘贴为链接 | 复制了现存本地文件或文件夹，支持多选，创建符号链接 |
| 图片转 PNG | 全部选中项是可读的非 PNG 图片，输出目录可写。只取首帧，重名会编号 |
| 复制路径 | Wayland 下可复制当前目录或选中的本地路径，多项分行 |
| 在此处打开终端、VSCode | 安装了 Kitty、Foot 或 xdg-terminal-exec，或安装了 code |
| 视频转 GIF、压缩视频、多媒体信息 | 安装 shorin-contrib-git、Kitty 或 Foot，以及 FFmpeg。媒体信息仅针对单个音视频文件 |
| 获取所有权 | 有其他用户拥有的选中项，不含符号链接，且安装 getown 和 pkexec |

粘贴操作在本地文件夹空白处显示。插件检查当前剪贴板，使用 cliphist-tui 已缓存的网页图片，不会自动访问网址。检查限时约 650 毫秒，图片数据上限为 128 MiB，超时或无法识别时隐藏操作。执行时重新读取剪贴板。

内置操作随包安装，不写入用户配置。旧版 Shorin 的同名脚本和同 ID 自定义动作优先，迁移时可备份并移除这些旧条目。个人脚本和其他自定义动作可以继续使用。

默认优先使用 Kitty，视频压缩画质为 2。可以在 `~/.config/Thunar/smart-actions.conf` 中单独写入 `terminal=foot` 或 `quality=5`，每项一行，画质范围为 1 到 10。

## 安装

在 Arch Linux 上可以从 AUR 安装：

```bash
yay -S thunar-smart-actions-git
```

在其他发行版上需要自己编译。先安装 Thunar 的开发文件、`pkg-config`、C 编译器、Python、Pillow、wl-clipboard、librsvg、xxhash、ImageMagick 和 libnotify，然后下载这个仓库，在仓库的目录里运行：

```bash
make
sudo make install
```

安装后需要重新启动 Thunar：运行 `thunar -q` 退出后台的 Thunar，再重新打开即可。

如果想卸载从 AUR 安装的插件，运行 `yay -Rns thunar-smart-actions-git` 即可。如果是自己编译安装的，在仓库的目录里运行 `sudo make uninstall`。

## 添加一个操作

`~/.config/Thunar/actions/` 里的每个可执行文件是菜单里的一项，文件名就是菜单上显示的文字。开头的「数字-」用来排序，不会显示；如果超过 9 个，需要从 `01-` 开始写，否则 `10-` 会排在 `2-` 前面。例如新建文件 `4-打开编辑器`：

```sh
#!/bin/sh
# Show-On: file
# Needs: mousepad
exec mousepad "$@"
```

然后运行 `chmod +x` 给它执行权限。不需要重新启动 Thunar，下一次打开右键菜单就会显示。

什么时候显示写在文件开头的注释里，每一行都可以不写：

| 注释 | 作用 |
|---|---|
| `# Show-On: background folder` | 在哪里点右键时显示：`background` 是文件夹里的空白处，`folder` 是选中的文件夹，`file` 是包含普通文件的选择。没有写时只在空白处显示 |
| `# Clipboard: image/` | 剪贴板里有这种类型的内容时才显示。写类型的开头即可，例如 `text/uri-list` 是复制的文件 |
| `# Needs: code` | 安装了这个程序时才显示 |

在空白处点击时，脚本的参数是当前文件夹；在文件夹上点击时，参数是选中的每一个文件夹。

## 设置快捷键

快捷键写在 `~/.config/Thunar/accels.scm` 里，名字是 `SmartActions::` 加上文件名。修改之前需要先运行 `thunar -q` 退出 Thunar，否则修改可能会被覆盖。

```scheme
(gtk_accel_path "<Actions>/ThunarActions/SmartActions::2-粘贴图片" "<Primary><Alt>v")
```

不满足显示条件时，快捷键也没有作用。

## 许可证

这个插件以 [GPL-3.0-or-later](LICENSE) 许可证发布。
