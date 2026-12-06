/*
 *  Generic Monitor plugin for the Xfce4 panel
 *  Header file for the panel-docked display elements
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

#ifndef _slots_h
#define _slots_h

#include "output_parser.h"

#include <gtk/gtk.h>
#include <libxfce4panel/libxfce4panel.h>

/* The row of output elements shown in the panel (created on demand
   and spare ones hidden. */
typedef struct GenmonSlots GenmonSlots;

/* Slots packed into box. css_provider attached to every element
   widget, font_provider to every label. */
GenmonSlots *
genmon_slots_new (XfcePanelPlugin *plugin,
                  GtkBox *box,
                  GtkCssProvider *css_provider,
                  GtkCssProvider *font_provider);

void
genmon_slots_free (GenmonSlots *slots);

/* Show the elements of output, in order */
void
genmon_slots_update (GenmonSlots *slots, const GenmonOutput *output);

/* Re-apply orientation and size after a panel mode or size change */
void
genmon_slots_relayout (GenmonSlots *slots);

#endif /* _slots_h */
