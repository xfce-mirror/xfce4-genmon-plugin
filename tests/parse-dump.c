/*
 *  Generic Monitor plugin for the Xfce4 panel
 *  parse-dump: show how the output parser reads a command's output
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License, or (at your option) any later version.
 *
 *  Usage:
 *    your-script.sh | build/tests/parse-dump
 *
 *  See tests/HOWTO.
 */

#include "output_parser.h"

#include <stdio.h>
#include <string.h>

/* Mirrors GENMON_MAX_ELEMENTS in panel-plugin/main.c */
#define MAX_ELEMENTS 9

static const char *type_names[] = { "txt", "img", "icon", "bar" };
G_STATIC_ASSERT (G_N_ELEMENTS (type_names) == GENMON_N_ELEMENT_TYPES);

int
main (void)
{
    GString *in = g_string_new (NULL);
    GenmonOutput *out;
    char buf[4096];
    size_t n;
    guint i;

    while ((n = fread (buf, 1, sizeof (buf), stdin)) > 0)
        g_string_append_len (in, buf, n);

    /* Strip one trailing newline, and show "No output" instead
       of empty output (or only whitespace) */
    if (in->len && in->str[in->len - 1] == '\n')
        g_string_truncate (in, in->len - 1);
    if (in->str[strspn (in->str, " \t\n\r\f\v")] == '\0')
    {
        printf ("no output: the panel shows \"No output\"\n");
        g_string_free (in, TRUE);
        return 0;
    }

    out = genmon_output_parse (in->str, MAX_ELEMENTS);

    printf ("plain:    %s\n", out->plain ? "yes (no tags: whole output shown as text)" : "no");
    printf ("elements: %u\n", out->elements->len);
    for (i = 0; i < out->elements->len; i++)
    {
        GenmonElement *e = g_ptr_array_index (out->elements, i);
        printf ("  %u. %-4s value=\"%s\"", i + 1, type_names[e->type], e->value);
        if (e->click)
            printf ("  click=\"%s\"", e->click);
        printf ("\n");
    }
    printf ("tool:     %s\n", out->tool ? out->tool : "(none)");
    printf ("css:      %s\n", out->css ? out->css : "(none)");

    genmon_output_free (out);
    g_string_free (in, TRUE);
    return 0;
}
