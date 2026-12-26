/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <unistd.h>
#include <sys/stat.h>
#define HELPER "/usr/lib/thunar-smart-actions/action"
#define PASTE "/usr/lib/thunar-smart-actions/paste.py"
#include "icons.h"
static gboolean hide_wallpaper;

/* Thunar's wallpaper provider belongs to the file manager package.
 * Leave its files intact and filter its menu item on Niri only. */
static gboolean
filter_menu (GSignalInvocationHint *hint, guint n, const GValue *args, gpointer data)
{
  GtkWidget *widget = g_value_get_object (args);
  if (GTK_IS_MENU (widget))
    {
      GList *children = gtk_container_get_children (GTK_CONTAINER (widget));
      for (GList *it = children; it; it = it->next)
        {
          if (!GTK_IS_MENU_ITEM (it->data)) continue;
          GtkMenuItem *item = GTK_MENU_ITEM (it->data);
          const gchar *path = gtk_menu_item_get_accel_path (item);
          const gchar *label = gtk_menu_item_get_label (item);
          if (hide_wallpaper && ((path && g_str_has_suffix (path, "/Twp::setwallpaper")) ||
              g_strcmp0 (label, g_dgettext ("thunar", "Set as wallpaper")) == 0))
            gtk_widget_hide (GTK_WIDGET (item));
          else decorate_item (item, label);
        }
      g_list_free (children);
    }
  return TRUE;
}

static void
setup_menu (void)
{
  const gchar *desktop = g_getenv ("XDG_CURRENT_DESKTOP");
  g_object_set (gtk_settings_get_default (), "gtk-menu-images", TRUE, NULL);
  hide_wallpaper = g_getenv ("NIRI_SOCKET") || (desktop && strstr (desktop, "niri"));
  g_signal_add_emission_hook (g_signal_lookup ("show", GTK_TYPE_WIDGET), 0, filter_menu, NULL, NULL);
}

static gboolean
installed (const gchar *name)
{
  g_autofree gchar *program = g_find_program_in_path (name);
  if (program) return TRUE;
  g_autofree gchar *fallback = g_build_filename ("/usr/lib/shorin-contrib", name, NULL);
  return g_file_test (fallback, G_FILE_TEST_IS_EXECUTABLE);
}

static void
append_action (GList **items, const gchar *cwd, GPtrArray *paths,
               const gchar *key, const gchar *name, const gchar *icon, const gchar *mode)
{
  g_autofree gchar *id = g_strconcat ("SmartActions::", key, NULL);
  if (g_str_has_prefix (key, "uca-action-"))
    {
      g_free (id);
      id = g_strdup (key);
    }
  else
    {
      g_autofree gchar *override = g_build_filename (g_get_user_config_dir (), "Thunar", "actions", key, NULL);
      if (g_file_test (override, G_FILE_TEST_IS_REGULAR)) return;
    }
  Action *action = g_new0 (Action, 1);
  action->cwd = g_strdup (cwd);
  action->argv = g_new0 (gchar *, paths->len + 3);
  action->argv[0] = g_strdup (HELPER);
  action->argv[1] = g_strdup (mode);
  for (guint i = 0; i < paths->len; i++)
    action->argv[i + 2] = g_strdup (paths->pdata[i]);
  ThunarxMenuItem *item = thunarx_menu_item_new (id, name, NULL, icon);
  g_signal_connect_data (item, "activate", G_CALLBACK (action_run), action, action_free, 0);
  *items = g_list_append (*items, item);
}

static void
defaults (GList **items, const gchar *cwd, GPtrArray *paths, GList *files)
{
  gboolean background = !files, folders = TRUE, png = !!files, media = !!files;
  gboolean videos = !!files, foreign = FALSE, safe = TRUE, gif = TRUE;
  gboolean wayland = g_getenv ("WAYLAND_DISPLAY") != NULL;
  g_autoptr(GHashTable) outputs = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
  guint i = 0;
  for (GList *lp = files; lp; lp = lp->next, ++i)
    {
      const gchar *path = paths->pdata[i];
      g_autofree gchar *mime = thunarx_file_info_get_mime_type (lp->data);
      g_autofree gchar *lower = g_ascii_strdown (path, -1);
      struct stat st;
      if (lstat (path, &st) || S_ISLNK (st.st_mode)) safe = FALSE;
      else if (st.st_uid != getuid ()) foreign = TRUE;
      folders &= !!thunarx_file_info_is_directory (lp->data);
      gboolean video = mime && g_str_has_prefix (mime, "video/");
      videos &= video;
      media &= video || (mime && g_str_has_prefix (mime, "audio/"));
      png &= mime && g_str_has_prefix (mime, "image/") && strcmp (mime, "image/png")
          && !g_str_has_suffix (lower, ".png") && !g_str_has_suffix (lower, ".apng")
          && access (path, R_OK) == 0;
      if (video || png)
        {
          g_autofree gchar *dir = g_path_get_dirname (path);
          if (access (dir, W_OK | X_OK)) gif = png = FALSE;
          if (video)
            {
              g_autofree gchar *base = g_strdup (path);
              gchar *dot = strrchr (base, '.');
              if (!dot || dot <= strrchr (base, '/')) { gif = FALSE; continue; }
              *dot = 0;
              g_autofree gchar *out = g_strconcat (base, ".gif", NULL);
              if (!lstat (out, &st) || !g_hash_table_add (outputs, g_strdup (out))) gif = FALSE;
            }
        }
    }
  if (background && wayland && !access (cwd, W_OK | X_OK))
    {
      gchar *argv[] = { "/usr/bin/timeout", "-k", "0.1", "0.65", "/usr/bin/python3", PASTE,
                        "probe", (gchar *)cwd, gtk_clipboard_get_owner (gtk_clipboard_get (GDK_SELECTION_CLIPBOARD)) ? own_uris : NULL, NULL };
      g_autofree gchar *probe = NULL;
      g_spawn_sync (NULL, argv, NULL, G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, &probe, NULL, NULL, NULL);
      if (probe && strstr (probe, "link"))
        append_action (items, cwd, paths, "1-粘贴为链接", "粘贴为链接", "insert-link", "link");
      if (probe && strstr (probe, "image"))
        append_action (items, cwd, paths, "2-粘贴图片", "粘贴为图片", "image-x-generic", "image");
    }
  if (folders && installed ("code"))
    append_action (items, cwd, paths, "3-在此处打开 VSCode", "在此处打开 VSCode", "visual-studio-code", "code");

  /* Keep the old IDs for shortcuts and avoid duplicating pre-migration UCAs. */
  g_autofree gchar *xml = g_build_filename (g_get_user_config_dir (), "Thunar", "uca.xml", NULL);
  g_autofree gchar *uca = NULL;
  g_file_get_contents (xml, &uca, NULL, NULL);
#define ADD(uid, title, icon, mode) do { if (!uca || !strstr (uca, uid)) \
    append_action (items, cwd, paths, "uca-action-" uid, title, icon, mode); } while (0)
  gboolean terminal = installed ("kitty") || installed ("foot");
  if (folders && paths->len == 1 && (terminal || installed ("xdg-terminal-exec")) &&
      (!uca || !strstr (uca, "exo-open --working-directory %f --launch TerminalEmulator")))
    ADD ("1763109685799433-1", "在此处打开终端", "utilities-terminal", "terminal");
  if (wayland)
    ADD ("1777523758694078-1", "复制路径", "edit-copy", "paths");
  if (png)
    ADD ("1769516013413116-2", "图片转 PNG", "image-x-generic", "png");
  if (videos && gif && terminal && installed ("video2gif") && installed ("ffmpeg"))
    ADD ("1769514623477685-1", "视频转 GIF", "video-x-generic", "gif");
  if (videos && terminal && installed ("compressvideos") && installed ("ffmpeg"))
    ADD ("1770021157399945-1", "压缩视频", "package-x-generic", "compress");
  if (media && paths->len == 1 && terminal && installed ("ffmpeg") && installed ("media-info"))
    ADD ("1769424941490550-1", "多媒体信息", "dialog-information", "info");
  if (safe && foreign && installed ("getown") && installed ("pkexec"))
    ADD ("1777472832087395-1", "获取所有权", "changes-prevent", "owner");
#undef ADD
}
