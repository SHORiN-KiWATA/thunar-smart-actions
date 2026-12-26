/* SPDX-License-Identifier: GPL-3.0-or-later */

/* 往 Thunar 的右键菜单里加自己的操作，并且只在用得上的时候显示。
 *
 * ~/.config/Thunar/actions/ 里的每个可执行文件是菜单里的一项，按文件名排序，文件名就是菜单上显示的文字。
 * 开头的“数字-”只用来排序，不会显示。什么时候显示写在文件开头的注释里，每一行都可以不写：
 *
 *   # Show-On: background folder    在哪里点右键时显示：空白处、选中的文件夹。没有写时只在空白处显示
 *   # Clipboard: image/             剪贴板里有这种类型的内容时才显示，写类型的开头即可
 *   # Needs: code                   安装了这个程序时才显示
 *
 * 在空白处运行时，参数是当前文件夹，工作目录也是它；在文件夹上运行时，参数是选中的每个文件夹。 */

#include <string.h>
#include <thunarx/thunarx.h>
#ifdef GDK_WINDOWING_WAYLAND
#include <gdk/gdkwayland.h>
#endif

typedef struct { GObject parent; } SmartActions;
typedef struct { GObjectClass parent; } SmartActionsClass;

typedef struct { gchar *cwd, **argv; } Action;

static void menu_provider_init (ThunarxMenuProviderIface *iface);

THUNARX_DEFINE_TYPE_WITH_CODE (SmartActions, smart_actions, G_TYPE_OBJECT,
                               THUNARX_IMPLEMENT_INTERFACE (THUNARX_TYPE_MENU_PROVIDER, menu_provider_init))

/* 剪贴板里现在有哪些类型。只查询类型，不读取内容。 */
static gchar **offered = NULL;

static void
targets_received (GtkClipboard *clipboard, GdkAtom *atoms, gint n_atoms, gpointer data)
{
  g_strfreev (offered);
  offered = g_new0 (gchar *, MAX (n_atoms, 0) + 1);
  for (gint n = 0; n < n_atoms; n++)
    offered[n] = gdk_atom_name (atoms[n]);
}

/* X11 要向复制的程序查询类型，它没有响应时不能让 Thunar 跟着卡住，所以在内容变化时异步查询。 */
/* When Thunar owns the clipboard, waiting for wl-paste on the GTK
 * thread would stall its own selection provider. Snapshot URI data
 * asynchronously and discard late replies on ownership changes. */
static gboolean read_targets (void);
static guint generation;
static gchar *own_uris;

static void
uris_received (GtkClipboard *clipboard, gchar **uris, gpointer serial)
{
  if (generation == GPOINTER_TO_UINT (serial) && uris)
    {
      gchar *list = g_strjoinv ("\n", uris);
      if (strlen (list) < 120000)
        own_uris = g_strdup (list);
      g_free (list);
    }
}

static void
clipboard_changed (GtkClipboard *clipboard)
{
  generation++;
  g_clear_pointer (&own_uris, g_free);
  if (!read_targets ()) gtk_clipboard_request_targets (clipboard, targets_received, NULL);
  if (gtk_clipboard_get_owner (clipboard))
    gtk_clipboard_request_uris (clipboard, uris_received, GUINT_TO_POINTER (generation));
}

/* Wayland 把类型和剪贴板一起发来，GDK 已经存在本机，convert 之后马上就能取出。不在 Wayland 上时返回 FALSE。
 * 不能等内容变化的通知：直接右键没有焦点的 Thunar 时，通知排在这次点击后面，菜单会按上一次的剪贴板显示。
 * 也不能用 gtk_clipboard_wait_for_targets：它会运行主循环，菜单建到一半就处理后面的点击，Thunar 会崩溃。 */
static gboolean
read_targets (void)
{
#ifdef GDK_WINDOWING_WAYLAND
  static GtkWidget *requestor = NULL;
  GdkWindow        *window;
  guchar           *atoms = NULL;
  gint              length;

  if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ()))
    {
      if (requestor == NULL)
        requestor = gtk_invisible_new ();
      window = gtk_widget_get_window (requestor);
      gdk_selection_convert (window, GDK_SELECTION_CLIPBOARD, gdk_atom_intern_static_string ("TARGETS"), GDK_CURRENT_TIME);
      length = gdk_selection_property_get (window, &atoms, NULL, NULL);
      targets_received (NULL, (GdkAtom *) atoms, length / (gint) sizeof (GdkAtom), NULL);
      g_free (atoms);
      return TRUE;
    }
#endif
  return FALSE;
}

static gboolean
is_offered (const gchar *type)
{
  for (gchar **lp = offered; lp != NULL && *lp != NULL; lp++)
    if (g_str_has_prefix (*lp, type))
      return TRUE;
  return FALSE;
}

/* 返回文件开头 "# <key>: a b" 里的 {a, b}，没有这一行时返回 NULL。 */
static gchar **
header (const gchar *head, const gchar *key)
{
  gchar       *start = g_strconcat ("\n# ", key, ":", NULL), *line;
  const gchar *found = strstr (head, start);
  gchar      **words = NULL;

  if (found != NULL)
    {
      found += strlen (start);
      line = g_strndup (found, strcspn (found, "\n"));
      words = g_regex_split_simple ("\\s+", g_strstrip (line), G_REGEX_RAW, 0);
      g_free (line);
    }
  g_free (start);
  return words;
}

static gboolean
is_useful (const gchar *script, const gchar *place)
{
  gchar     head[1024] = "\n"; /* 有了这个换行，写在第一行的条件也能找到 */
  gchar   **words, *program;
  gboolean  useful;
  FILE     *file = fopen (script, "r");

  if (file == NULL)
    return FALSE;
  head[1 + fread (head + 1, 1, sizeof (head) - 2, file)] = '\0';
  fclose (file);

  words = header (head, "Show-On");
  useful = words != NULL ? g_strv_contains ((const gchar *const *) words, place) : g_str_equal (place, "background");
  g_strfreev (words);

  words = header (head, "Clipboard");
  for (gchar **lp = words; useful && lp != NULL && (useful = *lp != NULL) && !is_offered (*lp); lp++) {}
  g_strfreev (words);

  words = header (head, "Needs");
  for (gchar **lp = words; useful && lp != NULL && *lp != NULL; lp++)
    {
      program = g_find_program_in_path (*lp);
      useful = program != NULL;
      g_free (program);
    }
  g_strfreev (words);
  return useful;
}

static void
action_free (gpointer data, GClosure *closure)
{
  Action *action = data;

  g_free (action->cwd);
  g_strfreev (action->argv);
  g_free (action);
}

static void
action_run (ThunarxMenuItem *item, Action *action)
{
  GError *error = NULL;

  if (!g_spawn_async (action->cwd, action->argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, &error))
    {
      g_warning ("%s", error->message);
      g_error_free (error);
    }
}

#include "menu.h"

/* paths 是交给脚本的所有路径，由这个函数释放。 */
static GList *
menu_items (const gchar *place, gchar *cwd, GPtrArray *paths, GList *files)
{
  gchar *scripts = g_build_filename (g_get_user_config_dir (), "Thunar", "actions", NULL);
  GDir  *dir = g_dir_open (scripts, 0, NULL);
  GList *names = NULL, *items = NULL;

  read_targets ();
  defaults (&items, cwd, paths, files);

  for (const gchar *name; dir != NULL && (name = g_dir_read_name (dir)) != NULL;)
    if (g_utf8_validate (name, -1, NULL) /* 菜单和排序只接受 UTF-8，其他编码的名字会让 Thunar 崩溃 */
        && *name != '.' && !g_str_has_suffix (name, "~")) /* 隐藏文件和编辑器留下的备份 */
      names = g_list_prepend (names, g_strdup (name));
  names = g_list_sort (names, (GCompareFunc) g_utf8_collate);

  for (GList *lp = names; lp != NULL; lp = lp->next)
    {
      gchar *script = g_build_filename (scripts, lp->data, NULL);

      if (g_file_test (script, G_FILE_TEST_IS_REGULAR) && g_file_test (script, G_FILE_TEST_IS_EXECUTABLE)
          && is_useful (script, place))
        {
          const gchar     *label = lp->data;
          gchar           *id = g_strconcat ("SmartActions::", label, NULL), **parts, *text;
          Action          *action = g_new (Action, 1);
          ThunarxMenuItem *item;

          label += strspn (label, "0123456789");
          label = (*label == '-' && label != (gchar *) lp->data) ? label + 1 : lp->data;

          action->cwd = g_strdup (cwd);
          action->argv = g_new0 (gchar *, paths->len + 2);
          action->argv[0] = g_strdup (script);
          for (guint n = 0; n < paths->len; n++)
            action->argv[n + 1] = g_strdup (paths->pdata[n]);

          /* GTK 把菜单文字里的 “_” 当成快捷字母的标记，写成 “__” 才会显示出来 */
          parts = g_strsplit (label, "_", 0);
          text = g_strjoinv ("__", parts);
          g_strfreev (parts);

          item = thunarx_menu_item_new (id, text, NULL, NULL);
          g_signal_connect_data (item, "activate", G_CALLBACK (action_run), action, action_free, 0);
          items = g_list_append (items, item);
          g_free (text);
          g_free (id);
        }
      g_free (script);
    }

  g_list_free_full (names, g_free);
  if (dir != NULL)
    g_dir_close (dir);
  g_free (scripts);
  g_free (cwd);
  g_ptr_array_unref (paths);
  return items;
}

static gchar *
file_path (ThunarxFileInfo *file)
{
  GFile *location = thunarx_file_info_get_location (file);
  gchar *path = g_file_get_path (location);

  g_object_unref (location);
  return path;
}

static GList *
folder_menu_items (ThunarxMenuProvider *provider, GtkWidget *window, ThunarxFileInfo *folder)
{
  GPtrArray *paths = g_ptr_array_new_with_free_func (g_free);
  gchar     *path = file_path (folder);

  if (path == NULL) /* 不是本机上的文件夹，例如回收站 */
    {
      g_ptr_array_unref (paths);
      return NULL;
    }
  g_ptr_array_add (paths, path);
  return menu_items ("background", g_strdup (path), paths, NULL);
}

static GList *
file_menu_items (ThunarxMenuProvider *provider, GtkWidget *window, GList *files)
{
  GPtrArray *paths = g_ptr_array_new_with_free_func (g_free);

  for (GList *lp = files; lp != NULL; lp = lp->next)
    {
      gchar *path = file_path (lp->data);

      if (path == NULL)
        {
          g_ptr_array_unref (paths);
          return NULL;
        }
      g_ptr_array_add (paths, path);
    }
  if (paths->len == 0)
    {
      g_ptr_array_unref (paths);
      return NULL;
    }
  const gchar *place = "folder";
  for (GList *lp = files; lp; lp = lp->next)
    if (!thunarx_file_info_is_directory (lp->data)) place = "file";
  return menu_items (place, g_path_get_dirname (paths->pdata[0]), paths, files);
}

static void
menu_provider_init (ThunarxMenuProviderIface *iface)
{
  iface->get_folder_menu_items = folder_menu_items;
  iface->get_file_menu_items = file_menu_items;
}

static void smart_actions_class_init (SmartActionsClass *klass) {}
static void smart_actions_init (SmartActions *self) {}

/* Thunar 会调用下面三个函数。 */
G_MODULE_EXPORT void
thunar_extension_initialize (ThunarxProviderPlugin *plugin)
{
  const gchar  *mismatch = thunarx_check_version (THUNARX_MAJOR_VERSION, THUNARX_MINOR_VERSION, THUNARX_MICRO_VERSION);
  static gulong watching = 0;

  if (mismatch != NULL)
    {
      g_warning ("Version mismatch: %s", mismatch);
      return;
    }
  smart_actions_register_type (plugin);

  /* 剪贴板变化时会调用这个插件里的函数，所以加载以后不再卸载。 */
  thunarx_provider_plugin_set_resident (plugin, TRUE);
  if (watching == 0)
    {
      GtkClipboard *clipboard = gtk_clipboard_get (GDK_SELECTION_CLIPBOARD);

      setup_menu ();
      watching = g_signal_connect (clipboard, "owner-change", G_CALLBACK (clipboard_changed), NULL);
      clipboard_changed (clipboard);
    }
}

G_MODULE_EXPORT void
thunar_extension_shutdown (void) {}

G_MODULE_EXPORT void
thunar_extension_list_types (const GType **types, gint *n_types)
{
  static GType list[1];

  list[0] = smart_actions_type;
  *types = list;
  *n_types = list[0] != G_TYPE_INVALID ? 1 : 0;
}
