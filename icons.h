/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

/* Use the same translation domains as the providers. GTK's accel path is
 * often NULL on context menus, including Cut, Copy and Trash. */
static const gchar *
menu_symbol (const gchar *label)
{
  static const struct { const gchar *label, *icon; } commands[] = {
    { "Cu_t", "edit-cut" }, { "_Copy", "edit-copy" }, { "_Paste", "edit-paste" },
    { "Mo_ve to Trash", "user-trash" }, { "_Delete", "edit-delete" },
    { "_Rename...", "document-edit" }, { "_Properties...", "dialog-information" },
    { "Create _Folder...", "folder-new" }, { "Create _Document", "document-new" },
    { "Arran_ge Items", "view-sort-ascending" }, { "_Send To", "send-to" },
    { "Ope_n With", "view-app-grid" }, { "_Open", "folder-open" },
    { "Ope_n With Other Application...", "application-x-executable" },
    { "Set Defa_ult Application...", "emblem-system" },
    { "Open in new _Tab", "tab-new" }, { "Open in new _Window", "window-new" },
    { "Ma_ke Link", "insert-link" }, { "_Add Bookmark", "bookmark-new" },
    { "Zoom I_n", "zoom-in" }, { "Zoom _Out", "zoom-out" },
    { "Normal Si_ze", "zoom-original" }, { "_Paste Into Folder", "edit-paste" },
    { "粘贴为图片", "insert-image" }, { "粘贴为链接", "insert-link" },
    { "复制路径", "copy-path" }, { "在此处打开终端", "utilities-terminal" },
    { "在此处打开 VSCode", "format-text-code" }, { "图片转 PNG", "image-x-generic" },
    { "视频转 GIF", "video-x-generic" }, { "压缩视频", "view-restore" },
    { "多媒体信息", "dialog-information" }, { "获取所有权", "changes-prevent" },
  };
  for (guint i = 0; i < G_N_ELEMENTS (commands); i++)
    if (g_str_equal (label, g_dgettext ("thunar", commands[i].label)))
      return commands[i].icon;
  if (g_str_equal (label, g_dgettext ("thunar-archive-plugin", "Create _Archive...")))
    return "package-x-generic";
  if (g_str_equal (label, g_dgettext ("thunar-archive-plugin", "Extract _Here")) ||
      g_str_equal (label, g_dgettext ("thunar-archive-plugin", "_Extract To...")))
    return "folder-download";
  return NULL;
}

static const gchar *
application_symbol (const gchar *label)
{
  static const struct { const gchar *name, *icon; } apps[] = {
    { "code", "format-text-code" }, { "sublime", "format-text-code" },
    { "firefox", "firefox" }, { "chrom", "chromium" }, { "browser", "web-browser" },
    { "imv", "image-x-generic" }, { "viewer", "image-x-generic" },
    { "upscal", "zoom-in" }, { "curtail", "zoom-out" },
    { "satty", "document-edit" }, { "swappy", "edit-select" },
    { "photo", "applications-graphics" }, { "vector", "draw-freehand" },
    { "gimp", "applications-graphics" }, { "inkscape", "draw-freehand" },
    { "mpv", "media-playback-start" }, { "vlc", "video-x-generic" },
    { "kitty", "utilities-terminal" }, { "foot", "utilities-terminal" },
    { "terminal", "utilities-terminal" }, { "editor", "accessories-text-editor" },
    { "mousepad", "accessories-text-editor" }, { "kate", "accessories-text-editor" },
    { "office", "x-office-document" }, { "pdf", "x-office-document" },
    { "archive", "package-x-generic" }, { "zip", "package-x-generic" },
  };
  g_autofree gchar *lower = g_ascii_strdown (label, -1);
  for (guint i = 0; i < G_N_ELEMENTS (apps); i++)
    if (strstr (lower, apps[i].name)) return apps[i].icon;
  return NULL;
}

/* Several packaged SVGs have context-fill-opacity attributes that GTK
 * accepts but renders fully transparent. Verify the actual alpha mask. */
static gboolean
visible_mask (GdkPixbuf *pix)
{
  if (!pix || !gdk_pixbuf_get_has_alpha (pix)) return FALSE;
  const guchar *pixels = gdk_pixbuf_read_pixels (pix);
  guint ink = 0;
  for (gint y = 0; y < gdk_pixbuf_get_height (pix); y++)
    for (gint x = 0; x < gdk_pixbuf_get_width (pix); x++)
      if (pixels[y * gdk_pixbuf_get_rowstride (pix) + 4 * x + 3] > 64 && ++ink >= 8)
        return TRUE;
  return FALSE;
}

static void
globe (cairo_t *cr)
{
  cairo_set_line_width (cr, 1.35);
  cairo_arc (cr, 8, 8, 6.6, 0, 2 * G_PI);
  cairo_stroke (cr);
  cairo_move_to (cr, 1.5, 8);
  cairo_line_to (cr, 14.5, 8);
  cairo_move_to (cr, 8, 1.5);
  cairo_curve_to (cr, 4, 5, 4, 11, 8, 14.5);
  cairo_curve_to (cr, 12, 11, 12, 5, 8, 1.5);
  cairo_stroke (cr);
}

/* The GTK icon size includes transparent padding. Measure the ink in
 * a supersampled 16-unit canvas once, then fit it to the Pango glyphs. */
static cairo_rectangle_t *
icon_bounds (GdkPixbuf *pix, double scale)
{
  gint w = gdk_pixbuf_get_width (pix), h = gdk_pixbuf_get_height (pix);
  gint left = w, top = h, right = 0, bottom = 0;
  const guchar *pixels = gdk_pixbuf_read_pixels (pix);
  for (gint y = 0; y < h; y++)
    for (gint x = 0; x < w; x++)
      if (pixels[y * gdk_pixbuf_get_rowstride (pix) + x * 4 + 3] > 64)
        {
          left = MIN (left, x);
          top = MIN (top, y);
          right = MAX (right, x + 1);
          bottom = MAX (bottom, y + 1);
        }
  cairo_rectangle_t *box = g_new (cairo_rectangle_t, 1);
  *box = (cairo_rectangle_t) { left / scale, top / scale, (right - left) / scale, (bottom - top) / scale };
  return box;
}

/* One square per menu, based on the font em rather than each label's ink.
 * At 11 pt and 96 dpi this gives a 13 logical pixel icon. */
static gint
menu_icon_size (GtkWidget *item)
{
  GtkWidget *menu = gtk_widget_get_parent (item);
  PangoContext *ctx = gtk_widget_get_pango_context (menu ? menu : item);
  const PangoFontDescription *font = pango_context_get_font_description (ctx);
  double em = pango_font_description_get_size (font) / (double) PANGO_SCALE;
  if (!pango_font_description_get_size_is_absolute (font))
    {
      double dpi = pango_cairo_context_get_resolution (ctx);
      em *= (dpi > 0 ? dpi : 96) / 72.;
    }
  /* Preserve the approved 13 px / 11 pt ratio at 96 dpi. Only round
   * the final result, so text scaling and absolute sizes work alike. */
  const double reference_em = 11.0 * 96.0 / 72.0;
  return MAX (1, (gint) (em * 13.0 / reference_em + 0.5));
}

/* Mask with the current foreground at draw time. This also strips accent
 * colours from multicolour symbolic SVGs and tracks hover/disabled states. */
static gboolean
paint_symbol (GtkWidget *item, cairo_t *cr, gpointer data)
{
  GtkWidget *child = gtk_bin_get_child (GTK_BIN (item));
  if (!child) return FALSE;
  gint x, y, height = 16;
  if (!gtk_widget_translate_coordinates (child, item, 0, 0, &x, &y)) return FALSE;
  gboolean rtl = gtk_widget_get_direction (item) == GTK_TEXT_DIR_RTL;
  gint offset = 16 + MAX (0, menu_icon_size (item) - 18 + 1) / 2;
  x = rtl ? x + gtk_widget_get_allocated_width (child) + offset : x - offset;
  /* In an application submenu align fallback symbols with GTK's native column. */
  GtkWidget *parent = gtk_widget_get_parent (item);
  if (GTK_IS_MENU (parent) && GTK_IS_MENU_ITEM (gtk_menu_get_attach_widget (GTK_MENU (parent))))
    {
      GList *rows = gtk_container_get_children (GTK_CONTAINER (parent));
      G_GNUC_BEGIN_IGNORE_DEPRECATIONS
      for (GList *r = rows; r; r = r->next)
        if (GTK_IS_IMAGE_MENU_ITEM (r->data))
          {
            GtkWidget *image = gtk_image_menu_item_get_image (GTK_IMAGE_MENU_ITEM (r->data));
            gint ix, iy;
            if (image && gtk_widget_translate_coordinates (image, item, 0, 0, &ix, &iy))
              {
                x = ix + gtk_widget_get_allocated_width (image) / 2;
                break;
              }
          }
      G_GNUC_END_IGNORE_DEPRECATIONS
      g_list_free (rows);
    }
  /* Center on the rendered glyphs, including the font's baseline offset. */
  if (GTK_IS_LABEL (child))
    {
      gint lx, ly;
      PangoRectangle ink;
      gtk_label_get_layout_offsets (GTK_LABEL (child), &lx, &ly);
      pango_layout_get_pixel_extents (gtk_label_get_layout (GTK_LABEL (child)), &ink, NULL);
      GtkAllocation allocation;
      gtk_widget_get_allocation (child, &allocation);
      if (ink.height > 0) height = ink.height;
      y += ly - allocation.y + ink.y;
    }
  else
    y += (gtk_widget_get_allocated_height (child) - 16) / 2;
  GtkStyleContext *style = gtk_widget_get_style_context (item);
  GdkRGBA fg;
  gtk_style_context_get_color (style, gtk_style_context_get_state (style), &fg);
  cairo_save (cr);
  cairo_new_path (cr);
  gdk_cairo_set_source_rgba (cr, &fg);
  const gchar *name = g_object_get_data (G_OBJECT (item), "smart-symbol");
  const cairo_rectangle_t *box = g_object_get_data (G_OBJECT (item), "smart-bounds");
  cairo_rectangle_t vector = { 1, 1, 14, 14 };
  if (g_str_equal (name, "format-text-code"))
    vector = (cairo_rectangle_t) { 0, 1.7, 16, 12.6 };
  if (g_str_equal (name, "copy-path"))
    vector = (cairo_rectangle_t) { .75, 1.75, 14.5, 12.5 };
  if (!box) box = &vector;
  double factor = menu_icon_size (item) / MAX (box->width, box->height);
  cairo_translate (cr, x, y + height / 2.);
  cairo_scale (cr, factor, factor);
  cairo_translate (cr, -box->x - box->width / 2, -box->y - box->height / 2);
  cairo_rectangle (cr, 0, 0, 16, 16);
  cairo_clip (cr);
  if (g_strcmp0 (name, "format-text-code") == 0)
    {
      cairo_set_line_width (cr, 1.6);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      cairo_move_to (cr, 4, 5); cairo_line_to (cr, 1, 8); cairo_line_to (cr, 4, 11);
      cairo_move_to (cr, 12, 5); cairo_line_to (cr, 15, 8); cairo_line_to (cr, 12, 11);
      cairo_move_to (cr, 9.5, 2.5); cairo_line_to (cr, 6.5, 13.5);
      cairo_stroke (cr);
    }
  else if (g_str_equal (name, "chromium"))
    {
      cairo_translate (cr, 8, 8);
      cairo_arc (cr, 0, 0, 2.5, 0, 2 * G_PI);
      cairo_fill (cr);
      for (gint i = 0; i < 3; i++)
        {
          cairo_arc (cr, 0, 0, 7, -2.5, -0.55);
          cairo_line_to (cr, 0, -3.6);
          cairo_arc_negative (cr, 0, 0, 3.6, -G_PI_2, -2.7);
          cairo_fill (cr);
          cairo_rotate (cr, 2 * G_PI / 3);
        }
    }
  else if (g_str_equal (name, "web-browser"))
    globe (cr);
  else if (g_str_equal (name, "copy-path"))
    {
      cairo_set_line_width (cr, 1.5);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
      cairo_move_to (cr, 1.5, 13.5); cairo_line_to (cr, 1.5, 2.5);
      cairo_line_to (cr, 6, 2.5); cairo_line_to (cr, 8, 4.5);
      cairo_line_to (cr, 14.5, 4.5); cairo_line_to (cr, 14.5, 13.5);
      cairo_close_path (cr);
      cairo_move_to (cr, 9, 7); cairo_line_to (cr, 7, 11);
      cairo_stroke (cr);
    }
  else
    {
      cairo_surface_t *mask = g_object_get_data (G_OBJECT (item), "smart-mask");
      if (mask) cairo_mask_surface (cr, mask, 0, 0);
      else if (g_str_equal (name, "firefox")) globe (cr);
      else
        {
          cairo_set_line_width (cr, 1.5);
          cairo_rectangle (cr, 1.75, 2.75, 12.5, 10.5);
          cairo_move_to (cr, 2, 6);
          cairo_line_to (cr, 14, 6);
          cairo_stroke (cr);
        }
    }
  cairo_restore (cr);
  return FALSE;
}

/* App launchers come from GAppInfo. Let GTK retain the original artwork
 * for any item we do not explicitly style, including third-party menus. */
static gboolean
has_artwork (GtkImage *image)
{
  GtkIconTheme *theme = gtk_icon_theme_get_for_screen (gtk_widget_get_screen (GTK_WIDGET (image)));
  switch (gtk_image_get_storage_type (image))
    {
    case GTK_IMAGE_EMPTY:
      return FALSE;
    case GTK_IMAGE_PIXBUF:
      {
        GdkPixbuf *pix = gtk_image_get_pixbuf (image);
        return pix && (!gdk_pixbuf_get_has_alpha (pix) || visible_mask (pix));
      }
    case GTK_IMAGE_ICON_NAME:
      {
        const gchar *name;
        gtk_image_get_icon_name (image, &name, NULL);
        return name && !g_str_has_prefix (name, "image-missing") && gtk_icon_theme_has_icon (theme, name);
      }
    case GTK_IMAGE_GICON:
      {
        GIcon *icon;
        gtk_image_get_gicon (image, &icon, NULL);
        if (!icon) return FALSE;
        g_autoptr(GtkIconInfo) info = gtk_icon_theme_lookup_by_gicon (theme, icon, 16, 0);
        return info != NULL;
      }
    default:
      return TRUE;
    }
}

/* Keep GAppInfo artwork and its colours. Some applications ship a much
 * larger transparent border than others, even at the same GTK pixel size. */
static void
size_application_icon (GtkImage *image, gint size)
{
  gtk_image_set_pixel_size (image, size);
  if (gtk_image_get_storage_type (image) != GTK_IMAGE_GICON) return;
  GIcon *icon = NULL;
  gtk_image_get_gicon (image, &icon, NULL);
  GtkIconTheme *theme = gtk_icon_theme_get_for_screen (gtk_widget_get_screen (GTK_WIDGET (image)));
  g_autoptr(GtkIconInfo) info = gtk_icon_theme_lookup_by_gicon (theme, icon, size * 3, GTK_ICON_LOOKUP_FORCE_SIZE);
  if (!info || gtk_icon_info_is_symbolic (info)) return;
  g_autoptr(GdkPixbuf) pix = gtk_icon_info_load_icon (info, NULL);
  if (!visible_mask (pix)) return;
  g_autofree cairo_rectangle_t *box = icon_bounds (pix, 1.);
  double longest = MAX (box->width, box->height);
  double full = MAX (gdk_pixbuf_get_width (pix), gdk_pixbuf_get_height (pix));
  gint adjusted = (gint) (size * full / longest + 0.5);
  gtk_image_set_pixel_size (image, MIN (adjusted, size + 4));
}

G_GNUC_BEGIN_IGNORE_DEPRECATIONS
static void
decorate_item (GtkMenuItem *item, const gchar *label)
{
  if (!label || !*label || GTK_IS_CHECK_MENU_ITEM (item)) return;
  GtkWidget *widget = GTK_WIDGET (item);
  /* Reserve extra room when the icon outgrows the normal GTK gutter. */
  GtkWidget *child = gtk_bin_get_child (GTK_BIN (item));
  if (GTK_IS_LABEL (child))
    {
      gint old = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (child), "smart-extra"));
      gint extra = MAX (0, menu_icon_size (widget) - 18);
      if (old != extra)
        {
          gtk_widget_set_margin_start (child, MAX (0, gtk_widget_get_margin_start (child) - old) + extra);
          g_object_set_data (G_OBJECT (child), "smart-extra", GINT_TO_POINTER (extra));
        }
    }
  if (g_object_get_data (G_OBJECT (item), "smart-symbol")) return;
  const gchar *name = menu_symbol (label);
  g_autofree gchar *original = NULL;
  if (GTK_IS_IMAGE_MENU_ITEM (item))
    {
      GtkWidget *image = gtk_image_menu_item_get_image (GTK_IMAGE_MENU_ITEM (item));
      if (!name && GTK_IS_IMAGE (image) && has_artwork (GTK_IMAGE (image)))
        {
          size_application_icon (GTK_IMAGE (image), menu_icon_size (widget));
          return;
        }
      if (GTK_IS_IMAGE (image) && gtk_image_get_storage_type (GTK_IMAGE (image)) == GTK_IMAGE_ICON_NAME)
        g_object_get (image, "icon-name", &original, NULL);
      gtk_image_menu_item_set_image (GTK_IMAGE_MENU_ITEM (item), NULL);
    }
  if (!name) name = application_symbol (label);
  if (!name && !GTK_IS_IMAGE_MENU_ITEM (item)) return;
  if (!name) name = original ? original : "application-x-executable";
  GtkIconTheme *theme = gtk_icon_theme_get_for_screen (gtk_widget_get_screen (widget));
  const gint scale = 4;
  const gchar *fallback = g_str_equal (name, "draw-freehand") ? "document-edit" : "application-x-executable";
  const gchar *choices[] = { name, original, fallback, "document-open" };
  for (guint i = 0; i < G_N_ELEMENTS (choices); i++)
    {
      if (g_str_equal (name, "chromium") || g_str_equal (name, "web-browser") ||
          g_str_equal (name, "copy-path") || g_str_equal (name, "format-text-code") ||
          (i && g_str_equal (name, "firefox"))) break;
      if (!choices[i]) continue;
      g_autofree gchar *key = g_str_has_suffix (choices[i], "-symbolic")
        ? g_strdup (choices[i]) : g_strconcat (choices[i], "-symbolic", NULL);
      g_autoptr(GtkIconInfo) info = gtk_icon_theme_lookup_icon_for_scale (
          theme, key, 16, scale, GTK_ICON_LOOKUP_FORCE_SIZE);
      if (!info || !gtk_icon_info_is_symbolic (info)) continue;
      g_autoptr(GdkPixbuf) pix = gtk_icon_info_load_icon (info, NULL);
      if (!visible_mask (pix)) continue;
      cairo_surface_t *mask = gdk_cairo_surface_create_from_pixbuf (pix, scale, NULL);
      g_object_set_data_full (G_OBJECT (item), "smart-bounds", icon_bounds (pix, scale), g_free);
      g_object_set_data_full (G_OBJECT (item), "smart-mask", mask, (GDestroyNotify) cairo_surface_destroy);
      break;
    }
  g_object_set_data_full (G_OBJECT (item), "smart-symbol", g_strdup (name), g_free);
  g_signal_connect_after (item, "draw", G_CALLBACK (paint_symbol), NULL);
}
G_GNUC_END_IGNORE_DEPRECATIONS
