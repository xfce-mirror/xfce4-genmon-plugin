/*
 *  Generic Monitor plugin for the Xfce4 panel
 *  Panel-docked display elements
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License, or (at your option) any later version.

 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.

 *  You should have received a copy of the GNU Lesser General Public
 *  License along with this library; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "slots.h"

#include <libxfce4ui/libxfce4ui.h>
#include <stdlib.h>

#define BORDER 2

struct GenmonSlots
{
    XfcePanelPlugin *plugin;
    GtkBox *box;
    GtkCssProvider *cssProvider;
    GtkCssProvider *fontProvider;
    GPtrArray *slots; /* Slot * in display order */
};

/* One position in the row holds a widget for every element kind. Only the
   one matching the current element is visible. */
typedef struct
{
    GtkWidget *wImage; /* <img> or <icon> */
    GtkWidget *wButton; /* clickable <img> or <icon> */
    GtkWidget *wImgButton; /* image inside wButton */
    GtkWidget *wValue; /* <txt> */
    GtkWidget *wValButton; /* clickable <txt> */
    GtkWidget *wValButtonLabel; /* label inside wValButton */
    GtkWidget *wBar; /* <bar> */
    GtkWidget *wBarButton; /* clickable <bar> */
    GtkWidget *wBarButtonBar; /* bar inside wBarButton */
    gboolean fIcon; /* showing an <icon>: follows the panel icon size */
    gchar *iconName;
    gchar *onClickCmd;
} Slot;


/**************************************************************/
static void
RunCommand (GtkWidget *p_wButton, void *p_pvSlot)
/* Execute the slot's click command */
{
    Slot *poSlot = p_pvSlot;
    GError *error = NULL;

    if (!poSlot->onClickCmd)
        return;

    xfce_spawn_command_line (gdk_screen_get_default (), poSlot->onClickCmd, 0, 0, 1, &error);
    if (error)
    {
        char *first = g_strdup_printf (_("Could not run \"%s\""), poSlot->onClickCmd);
        xfce_message_dialog (NULL, _("Xfce Panel"),
                             "dialog-error", first, error->message,
                             "gtk-close", GTK_RESPONSE_OK, NULL);
        g_error_free (error);
        g_free (first);
    }
}

/**************************************************************/
static void
AddClassAndProvider (GtkWidget *w, const char *cssClass, GtkCssProvider *provider)
{
    GtkStyleContext *context = gtk_widget_get_style_context (w);

    if (cssClass)
        gtk_style_context_add_class (context, cssClass);
    if (provider)
        gtk_style_context_add_provider (context, GTK_STYLE_PROVIDER (provider),
                                        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

/**************************************************************/
static GtkWidget *
NewButton (GenmonSlots *poSlots, Slot *poSlot, GtkWidget *child, const char *cssClass)
{
    GtkWidget *button = xfce_panel_create_button ();

    AddClassAndProvider (button, cssClass, poSlots->cssProvider);
    gtk_container_add (GTK_CONTAINER (button), child);
    gtk_container_set_border_width (GTK_CONTAINER (button), 0);
    xfce_panel_plugin_add_action_widget (poSlots->plugin, button);
    g_signal_connect (button, "clicked", G_CALLBACK (RunCommand), poSlot);
    return button;
}

/**************************************************************/
static void
ApplyGeometry (GenmonSlots *poSlots, Slot *poSlot)
/* orientation and size of a slot's widgets, from the panel's current state */
{
    XfcePanelPlugin *plugin = poSlots->plugin;
    XfcePanelPluginMode mode = xfce_panel_plugin_get_mode (plugin);
    gint size = xfce_panel_plugin_get_size (plugin);
    gint angle = (mode == XFCE_PANEL_PLUGIN_MODE_VERTICAL) ? -90 : 0;
    GtkWidget *bars[] = { poSlot->wBar, poSlot->wBarButtonBar };
    gint icon_size;
    guint i;

    gtk_label_set_angle (GTK_LABEL (poSlot->wValue), angle);
    gtk_label_set_angle (GTK_LABEL (poSlot->wValButtonLabel), angle);

    /* bars run across the panel, spanning its thickness */
    for (i = 0; i < G_N_ELEMENTS (bars); i++)
    {
        if (mode == XFCE_PANEL_PLUGIN_MODE_HORIZONTAL)
        {
            gtk_orientable_set_orientation (GTK_ORIENTABLE (bars[i]), GTK_ORIENTATION_VERTICAL);
            gtk_progress_bar_set_inverted (GTK_PROGRESS_BAR (bars[i]), TRUE);
            gtk_widget_set_size_request (bars[i], 8, size > BORDER ? size - BORDER * 2 : -1);
        }
        else
        {
            gtk_orientable_set_orientation (GTK_ORIENTABLE (bars[i]), GTK_ORIENTATION_HORIZONTAL);
            gtk_progress_bar_set_inverted (GTK_PROGRESS_BAR (bars[i]), FALSE);
            gtk_widget_set_size_request (bars[i], size > BORDER ? size - BORDER * 2 : -1, 8);
        }
    }

    if (poSlot->fIcon)
    {
        size /= xfce_panel_plugin_get_nrows (plugin);
        gtk_widget_set_size_request (poSlot->wButton, size, size);

        icon_size = xfce_panel_plugin_get_icon_size (plugin);
        gtk_image_set_from_icon_name (GTK_IMAGE (poSlot->wImage), poSlot->iconName, icon_size);
        gtk_image_set_pixel_size (GTK_IMAGE (poSlot->wImage), icon_size);
        gtk_image_set_from_icon_name (GTK_IMAGE (poSlot->wImgButton), poSlot->iconName, icon_size);
        gtk_image_set_pixel_size (GTK_IMAGE (poSlot->wImgButton), icon_size);
    }
    else
        gtk_widget_set_size_request (poSlot->wButton, -1, -1);
}

/**************************************************************/
static Slot *
NewSlot (GenmonSlots *poSlots)
/* create a slot's widgets (all hidden) at the end of the row */
{
    Slot *poSlot = g_new0 (Slot, 1);
    GtkBox *box = poSlots->box;

    poSlot->wImage = gtk_image_new ();
    AddClassAndProvider (poSlot->wImage, "genmon_image", poSlots->cssProvider);
    gtk_box_pack_start (box, poSlot->wImage, TRUE, FALSE, 0);

    poSlot->wImgButton = gtk_image_new ();
    AddClassAndProvider (poSlot->wImgButton, NULL, poSlots->cssProvider);
    gtk_widget_show (poSlot->wImgButton);
    poSlot->wButton = NewButton (poSlots, poSlot, poSlot->wImgButton, "genmon_imagebutton");
    gtk_box_pack_start (box, poSlot->wButton, TRUE, FALSE, 0);

    poSlot->wValue = gtk_label_new ("");
    AddClassAndProvider (poSlot->wValue, "genmon_value", poSlots->cssProvider);
    AddClassAndProvider (poSlot->wValue, NULL, poSlots->fontProvider);
    gtk_label_set_justify (GTK_LABEL (poSlot->wValue), GTK_JUSTIFY_CENTER);
    gtk_box_pack_start (box, poSlot->wValue, TRUE, FALSE, 0);

    poSlot->wValButtonLabel = gtk_label_new ("");
    AddClassAndProvider (poSlot->wValButtonLabel, NULL, poSlots->fontProvider);
    gtk_label_set_justify (GTK_LABEL (poSlot->wValButtonLabel), GTK_JUSTIFY_CENTER);
    gtk_widget_show (poSlot->wValButtonLabel);
    poSlot->wValButton = NewButton (poSlots, poSlot, poSlot->wValButtonLabel, "genmon_valuebutton");
    gtk_box_pack_start (box, poSlot->wValButton, TRUE, FALSE, 0);

    poSlot->wBar = gtk_progress_bar_new ();
    AddClassAndProvider (poSlot->wBar, "genmon_progressbar", poSlots->cssProvider);
    gtk_box_pack_start (box, poSlot->wBar, FALSE, FALSE, 0);

    poSlot->wBarButtonBar = gtk_progress_bar_new ();
    AddClassAndProvider (poSlot->wBarButtonBar, "genmon_progressbar", poSlots->cssProvider);
    gtk_widget_show (poSlot->wBarButtonBar);
    poSlot->wBarButton = NewButton (poSlots, poSlot, poSlot->wBarButtonBar, "genmon_barbutton");
    gtk_box_pack_start (box, poSlot->wBarButton, FALSE, FALSE, 0);

    ApplyGeometry (poSlots, poSlot);
    return poSlot;
}

/**************************************************************/
static void
SlotFree (gpointer data)
{
    Slot *poSlot = data;

    g_free (poSlot->iconName);
    g_free (poSlot->onClickCmd);
    g_free (poSlot);
}

/**************************************************************/
static void
ShowElement (GenmonSlots *poSlots, Slot *poSlot, const GenmonElement *poElement, gboolean fPlain)
/* display one element in a slot; NULL hides the slot */
{
    gboolean fClick = poElement && poElement->click;
    gboolean fImage = FALSE, fText = FALSE, fBar = FALSE;
    gchar *markup;
    int value;

    g_free (poSlot->onClickCmd);
    poSlot->onClickCmd = fClick ? g_strdup (poElement->click) : NULL;
    poSlot->fIcon = FALSE;

    if (poElement)
        switch (poElement->type)
        {
            case GENMON_ELEMENT_TXT:
                fText = TRUE;
                if (fPlain)
                {
                    gtk_label_set_text (GTK_LABEL (poSlot->wValue), poElement->value);
                    gtk_label_set_text (GTK_LABEL (poSlot->wValButtonLabel), poElement->value);
                }
                else
                {
                    markup = genmon_escape_ampersands (poElement->value);
                    gtk_label_set_markup (GTK_LABEL (poSlot->wValue), markup);
                    gtk_label_set_markup (GTK_LABEL (poSlot->wValButtonLabel), markup);
                    g_free (markup);
                }
                break;

            case GENMON_ELEMENT_IMG:
                fImage = TRUE;
                gtk_image_set_from_file (GTK_IMAGE (poSlot->wImage), poElement->value);
                gtk_image_set_from_file (GTK_IMAGE (poSlot->wImgButton), poElement->value);
                break;

            case GENMON_ELEMENT_ICON:
                fImage = TRUE;
                poSlot->fIcon = TRUE;
                g_free (poSlot->iconName);
                poSlot->iconName = g_strdup (poElement->value);
                break;

            case GENMON_ELEMENT_BAR:
                fBar = TRUE;
                value = CLAMP (atoi (poElement->value), 0, 100);
                gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (poSlot->wBar), (float) value / 100.0);
                gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (poSlot->wBarButtonBar), (float) value / 100.0);
                break;

            default:
                break;
        }

    /* icon images and button size depend on the panel */
    ApplyGeometry (poSlots, poSlot);

    gtk_widget_set_visible (poSlot->wImage, fImage && !fClick);
    gtk_widget_set_visible (poSlot->wButton, fImage && fClick);
    gtk_widget_set_visible (poSlot->wValue, fText && !fClick);
    gtk_widget_set_visible (poSlot->wValButton, fText && fClick);
    gtk_widget_set_visible (poSlot->wBar, fBar && !fClick);
    gtk_widget_set_visible (poSlot->wBarButton, fBar && fClick);
}

/**************************************************************/
GenmonSlots *
genmon_slots_new (XfcePanelPlugin *plugin,
                  GtkBox *box,
                  GtkCssProvider *css_provider,
                  GtkCssProvider *font_provider)
{
    GenmonSlots *poSlots = g_new0 (GenmonSlots, 1);

    poSlots->plugin = plugin;
    poSlots->box = box;
    poSlots->cssProvider = g_object_ref (css_provider);
    poSlots->fontProvider = g_object_ref (font_provider);
    poSlots->slots = g_ptr_array_new_with_free_func (SlotFree);
    genmon_slots_relayout (poSlots);
    return poSlots;
}

/**************************************************************/
void
genmon_slots_free (GenmonSlots *poSlots)
{
    if (!poSlots)
        return;
    g_ptr_array_unref (poSlots->slots);
    g_object_unref (poSlots->cssProvider);
    g_object_unref (poSlots->fontProvider);
    g_free (poSlots);
}

/**************************************************************/
void
genmon_slots_update (GenmonSlots *poSlots, const GenmonOutput *poOutput)
{
    guint i;

    while (poSlots->slots->len < poOutput->elements->len)
        g_ptr_array_add (poSlots->slots, NewSlot (poSlots));

    for (i = 0; i < poSlots->slots->len; i++)
        ShowElement (poSlots, g_ptr_array_index (poSlots->slots, i),
                     i < poOutput->elements->len ? g_ptr_array_index (poOutput->elements, i) : NULL,
                     poOutput->plain);
}

/**************************************************************/
void
genmon_slots_relayout (GenmonSlots *poSlots)
{
    XfcePanelPluginMode mode = xfce_panel_plugin_get_mode (poSlots->plugin);
    guint i;

    /* elements follow each other along the panel; a deskbar stacks them */
    gtk_orientable_set_orientation (GTK_ORIENTABLE (poSlots->box),
                                    mode == XFCE_PANEL_PLUGIN_MODE_HORIZONTAL
                                        ? GTK_ORIENTATION_HORIZONTAL
                                        : GTK_ORIENTATION_VERTICAL);
    for (i = 0; i < poSlots->slots->len; i++)
        ApplyGeometry (poSlots, g_ptr_array_index (poSlots->slots, i));
}
