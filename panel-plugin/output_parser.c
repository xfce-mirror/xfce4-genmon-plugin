/*
 *  Generic Monitor plugin for the Xfce4 panel
 *  Parse the tagged output of the spawned command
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

#include "output_parser.h"

#include <ctype.h>
#include <string.h>

typedef enum
{
    TAG_ELEMENT, /* creates a displayable element */
    TAG_CLICK, /* click command for an element */
    TAG_TOOL, /* tooltip for an element */
    TAG_CSS /* custom CSS for an element */
} TagKind;

typedef struct
{
    const gchar *open;
    const gchar *close;
    TagKind kind;
    GenmonElementType type; /* for TAG_ELEMENT and TAG_CLICK */
} TagDef;

/* current list of tags that are processed */
static const TagDef tags[] = {
    { "<txt>", "</txt>", TAG_ELEMENT, GENMON_ELEMENT_TXT },
    { "<img>", "</img>", TAG_ELEMENT, GENMON_ELEMENT_IMG },
    { "<icon>", "</icon>", TAG_ELEMENT, GENMON_ELEMENT_ICON },
    { "<bar>", "</bar>", TAG_ELEMENT, GENMON_ELEMENT_BAR },
    { "<txtclick>", "</txtclick>", TAG_CLICK, GENMON_ELEMENT_TXT },
    { "<imgclick>", "</imgclick>", TAG_CLICK, GENMON_ELEMENT_IMG },
    /* Deprecated <click> is kept for backwards compatibility. Both
       spellings feed the same queue, in output order */
    { "<click>", "</click>", TAG_CLICK, GENMON_ELEMENT_IMG },
    { "<iconclick>", "</iconclick>", TAG_CLICK, GENMON_ELEMENT_ICON },
    { "<barclick>", "</barclick>", TAG_CLICK, GENMON_ELEMENT_BAR },
    { "<tool>", "</tool>", TAG_TOOL, 0 },
    { "<css>", "</css>", TAG_CSS, 0 },
};


static void
element_free (gpointer data)
{
    GenmonElement *element = data;

    g_free (element->value);
    g_free (element->click);
    g_free (element);
}


static gboolean
is_blank (const gchar *s)
/* TRUE if CMD is empty or only whitespace */
/* This will allow blank <*click> placeholders so you can position
   click commands within a sequence of similar elements */
{
    for (; *s; s++)
        if (!g_ascii_isspace ((unsigned char) *s))
            return FALSE;
    return TRUE;
}


static GenmonElement *
element_new (GenmonElementType type, gchar *value)
/* takes ownership of value */
{
    GenmonElement *element = g_new0 (GenmonElement, 1);

    element->type = type;
    element->value = value;
    return element;
}


static void
append_joined (GString **acc, const gchar *content)
/* create *acc on first use, otherwise append to existing */
{
    if (*acc == NULL)
        *acc = g_string_new (content);
    else
    {
        g_string_append_c (*acc, '\n');
        g_string_append (*acc, content);
    }
}


static const TagDef *
find_next_tag (const gchar *pos, const gchar **found)
/* return the tag whose opening marker occurs first at or after pos */
{
    const TagDef *best = NULL;
    const gchar *p;
    gsize i;

    *found = NULL;
    for (i = 0; i < G_N_ELEMENTS (tags); i++)
    {
        p = strstr (pos, tags[i].open);
        if (p && (*found == NULL || p < *found))
        {
            *found = p;
            best = &tags[i];
        }
    }
    return best;
}

/* Main parser routine */
GenmonOutput *
genmon_output_parse (const gchar *text, guint max_elements)
{
    GenmonOutput *output = g_new0 (GenmonOutput, 1);
    GPtrArray *clicks[GENMON_N_ELEMENT_TYPES];
    guint n_of_type[GENMON_N_ELEMENT_TYPES] = { 0 };
    GString *tool = NULL;
    GString *css = NULL;
    gboolean tagged = FALSE;
    const TagDef *tag;
    const gchar *pos = text;
    const gchar *open;
    const gchar *start;
    const gchar *end;
    gchar *content;
    GenmonElement *element;
    guint i, n;

    output->elements = g_ptr_array_new_with_free_func (element_free);
    for (i = 0; i < GENMON_N_ELEMENT_TYPES; i++)
        clicks[i] = g_ptr_array_new_with_free_func (g_free);

    while ((tag = find_next_tag (pos, &open)) != NULL)
    {
        start = open + strlen (tag->open);
        end = strstr (start, tag->close);
        if (end == NULL)
        {
            /* unterminated tag: ignore the opening marker and go on */
            pos = start;
            continue;
        }
        content = g_strndup (start, end - start);
        pos = end + strlen (tag->close);

        switch (tag->kind)
        {
            case TAG_ELEMENT:
                tagged = TRUE;
                if (output->elements->len < max_elements)
                    g_ptr_array_add (output->elements, element_new (tag->type, content));
                else
                    g_free (content);
                break;
            case TAG_CLICK:
                /* An empty click tag is a placeholder to allow aligning of <*click>
                   tags with a specific element in a sequence */
                if (is_blank (content))
                    g_clear_pointer (&content, g_free);
                g_ptr_array_add (clicks[tag->type], content);
                break;
            case TAG_TOOL:
                tagged = TRUE;
                append_joined (&tool, content);
                g_free (content);
                break;
            case TAG_CSS:
                tagged = TRUE;
                append_joined (&css, content);
                g_free (content);
                break;
        }
    }

    /* n-th click command of a type goes to the n-th element of that type */
    for (i = 0; i < output->elements->len; i++)
    {
        element = g_ptr_array_index (output->elements, i);
        n = n_of_type[element->type]++;
        if (n < clicks[element->type]->len)
            element->click = g_strdup (g_ptr_array_index (clicks[element->type], n));
    }
    for (i = 0; i < GENMON_N_ELEMENT_TYPES; i++)
        g_ptr_array_unref (clicks[i]);

    output->tool = tool ? g_string_free (tool, FALSE) : NULL;
    output->css = css ? g_string_free (css, FALSE) : NULL;

    /* For backwards compatibility - if no recognised tags (click tags alone don't count),
       the whole output is displayed as plain text */
    if (!tagged)
    {
        output->plain = TRUE;
        g_ptr_array_add (output->elements, element_new (GENMON_ELEMENT_TXT, g_strdup (text)));
    }

    return output;
}


void
genmon_output_free (GenmonOutput *output)
{
    if (output == NULL)
        return;
    g_ptr_array_unref (output->elements);
    g_free (output->tool);
    g_free (output->css);
    g_free (output);
}


gchar *
genmon_escape_ampersands (const gchar *s)
{
    static const char *ent[] = { "&amp;", "&lt;", "&gt;", "&quot;", "&apos;", "&#" };
    GString *out = g_string_new (NULL);
    size_t i;

    for (; *s; s++)
    {
        gboolean keep = FALSE;

        if (*s == '&')
            for (i = 0; i < G_N_ELEMENTS (ent) && !keep; i++)
                keep = g_str_has_prefix (s, ent[i]);

        if (*s == '&' && !keep)
            g_string_append (out, "&amp;");
        else
            g_string_append_c (out, *s);
    }
    return g_string_free (out, FALSE);
}
