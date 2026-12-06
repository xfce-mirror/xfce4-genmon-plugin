/*
 *  Generic Monitor plugin for the Xfce4 panel
 *  Header file to parse the tagged output of the spawned command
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

#ifndef _output_parser_h
#define _output_parser_h

#include <glib.h>

/* Kinds of displayable elements, one per content tag */
typedef enum
{
    GENMON_ELEMENT_TXT, /* <txt>  clicked via <txtclick> */
    GENMON_ELEMENT_IMG, /* <img>  clicked via <imgclick> (or deprecated <click>) */
    GENMON_ELEMENT_ICON, /* <icon> clicked via <iconclick> */
    GENMON_ELEMENT_BAR, /* <bar>  clicked via <barclick> */
    GENMON_N_ELEMENT_TYPES
} GenmonElementType;

typedef struct GenmonElement
{
    GenmonElementType type;
    gchar *value; /* tag content: markup, image path, icon name or bar value */
    gchar *click; /* command to run when clicked, or NULL */
} GenmonElement;

typedef struct GenmonOutput
{
    GPtrArray *elements; /* GenmonElement *, in output order */
    gchar *tool; /* all <tool> contents joined by newlines, or NULL */
    gchar *css; /* all <css> contents joined by newlines, or NULL */
    gboolean plain; /* no tags found: elements holds the whole output as
                       one TXT element, to be shown as plain text */
} GenmonOutput;

/* Parse the output of the command.
   Content tags (<txt>, <img>, <icon>, <bar>) become elements in the order
   they appear; those beyond max_elements are ignored. The n-th click tag of
   a kind is attached to the n-th element of the matching type, wherever it
   appears in the output. */
GenmonOutput *
genmon_output_parse (const gchar *text, guint max_elements);

void
genmon_output_free (GenmonOutput *output);

/* Escape every '&' that does not already start an entity, so text from
   scripts can be used as Pango markup. Returns a newly allocated string. */
gchar *
genmon_escape_ampersands (const gchar *text);

#endif /* _output_parser_h */
