/*
 *  Generic Monitor plugin for the Xfce4 panel
 *  Unit tests for the command output parser
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License, or (at your option) any later version.
 */

#undef G_DISABLE_ASSERT /* fix assertions in build releases */

#include "output_parser.h"

#define TEST_MAX_ELEMENTS 9

static GenmonElement *
el (GenmonOutput *o, guint i)
{
    g_assert_cmpuint (i, <, o->elements->len);
    return g_ptr_array_index (o->elements, i);
}

static void
assert_el (GenmonOutput *o, guint i, GenmonElementType type, const gchar *value, const gchar *click)
{
    g_assert_cmpint (el (o, i)->type, ==, type);
    g_assert_cmpstr (el (o, i)->value, ==, value);
    g_assert_cmpstr (el (o, i)->click, ==, click);
}

static void
test_legacy (void)
{
    /* Pre-refactor script: one of each, clicks after content */
    GenmonOutput *o = genmon_output_parse ("<img>/a.png</img><click>c1</click>"
                                           "<txt><b>CPU</b> 4%</txt><txtclick>c2</txtclick>"
                                           "<bar>42</bar><tool>Load &amp; more</tool>",
                                           TEST_MAX_ELEMENTS);
    g_assert_false (o->plain);
    g_assert_cmpuint (o->elements->len, ==, 3);
    assert_el (o, 0, GENMON_ELEMENT_IMG, "/a.png", "c1");
    assert_el (o, 1, GENMON_ELEMENT_TXT, "<b>CPU</b> 4%", "c2");
    assert_el (o, 2, GENMON_ELEMENT_BAR, "42", NULL);
    g_assert_cmpstr (o->tool, ==, "Load &amp; more");
    g_assert_null (o->css);
    genmon_output_free (o);
}

static void
test_plain (void)
{
    /* Test plain text and <txt> */
    GenmonOutput *o = genmon_output_parse ("plain & <text>", TEST_MAX_ELEMENTS);
    g_assert_true (o->plain);
    g_assert_cmpuint (o->elements->len, ==, 1);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "plain & <text>", NULL);
    genmon_output_free (o);

    /* click tags alone did not count as tags before either */
    o = genmon_output_parse ("x<click>c</click>", TEST_MAX_ELEMENTS);
    g_assert_true (o->plain);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "x<click>c</click>", NULL);
    genmon_output_free (o);

    /* unterminated tag: plain text, as before */
    o = genmon_output_parse ("<txt>abc", TEST_MAX_ELEMENTS);
    g_assert_true (o->plain);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "<txt>abc", NULL);
    genmon_output_free (o);
}

static void
test_tool_only (void)
{
    /* Tooltip test */
    GenmonOutput *o = genmon_output_parse ("<tool>tip</tool>", TEST_MAX_ELEMENTS);
    g_assert_false (o->plain);
    g_assert_cmpuint (o->elements->len, ==, 0);
    g_assert_cmpstr (o->tool, ==, "tip");
    genmon_output_free (o);
}

static void
test_order (void)
{
    /* Element order test */
    GenmonOutput *o = genmon_output_parse ("<bar>10</bar>junk<txt>a</txt><icon>x</icon><img>p</img><txt>b</txt>", TEST_MAX_ELEMENTS);
    g_assert_cmpuint (o->elements->len, ==, 5);
    assert_el (o, 0, GENMON_ELEMENT_BAR, "10", NULL);
    assert_el (o, 1, GENMON_ELEMENT_TXT, "a", NULL);
    assert_el (o, 2, GENMON_ELEMENT_ICON, "x", NULL);
    assert_el (o, 3, GENMON_ELEMENT_IMG, "p", NULL);
    assert_el (o, 4, GENMON_ELEMENT_TXT, "b", NULL);
    genmon_output_free (o);
}

static void
test_click_pairing (void)
{
    /* Click-pairing test - the one <iconclick> belongs to the first <icon> */
    GenmonOutput *o = genmon_output_parse ("<icon>a</icon><icon>b</icon><iconclick>c1</iconclick>", TEST_MAX_ELEMENTS);
    assert_el (o, 0, GENMON_ELEMENT_ICON, "a", "c1");
    assert_el (o, 1, GENMON_ELEMENT_ICON, "b", NULL);
    genmon_output_free (o);

    /* position of click tags is irrelevant; types don't mix */
    o = genmon_output_parse ("<txtclick>t1</txtclick><iconclick>i1</iconclick><txt>x</txt>"
                             "<icon>y</icon><txt>z</txt><txtclick>t2</txtclick><click>orphan</click>",
                             TEST_MAX_ELEMENTS);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "x", "t1");
    assert_el (o, 1, GENMON_ELEMENT_ICON, "y", "i1");
    assert_el (o, 2, GENMON_ELEMENT_TXT, "z", "t2");
    genmon_output_free (o);

    /* <barclick> pairs with <bar> the same way */
    o = genmon_output_parse ("<bar>1</bar><barclick>b1</barclick><txt>t</txt><bar>2</bar>"
                             "<barclick>b2</barclick>",
                             TEST_MAX_ELEMENTS);
    assert_el (o, 0, GENMON_ELEMENT_BAR, "1", "b1");
    assert_el (o, 1, GENMON_ELEMENT_TXT, "t", NULL);
    assert_el (o, 2, GENMON_ELEMENT_BAR, "2", "b2");
    genmon_output_free (o);
}

static void
test_imgclick (void)
{
    /* both <imgclick> and <click> pair with <img>, for now */
    GenmonOutput *o = genmon_output_parse ("<img>a</img><img>b</img><imgclick>c1</imgclick>",
                                           TEST_MAX_ELEMENTS);
    assert_el (o, 0, GENMON_ELEMENT_IMG, "a", "c1");
    assert_el (o, 1, GENMON_ELEMENT_IMG, "b", NULL);
    genmon_output_free (o);

    /* the two spellings share one queue */
    o = genmon_output_parse ("<click>old</click><img>a</img><img>b</img><img>c</img>"
                             "<imgclick>new</imgclick><click>old2</click>",
                             TEST_MAX_ELEMENTS);
    assert_el (o, 0, GENMON_ELEMENT_IMG, "a", "old");
    assert_el (o, 1, GENMON_ELEMENT_IMG, "b", "new");
    assert_el (o, 2, GENMON_ELEMENT_IMG, "c", "old2");
    genmon_output_free (o);

    /* like every click tag, <imgclick> alone does not make output tagged */
    o = genmon_output_parse ("x<imgclick>c</imgclick>", TEST_MAX_ELEMENTS);
    g_assert_true (o->plain);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "x<imgclick>c</imgclick>", NULL);
    genmon_output_free (o);
}

static void
test_click_placeholder (void)
{
    /* empty or blank click tags keep their place but give no command */
    GenmonOutput *o = genmon_output_parse ("<bar>1</bar><bar>2</bar><bar>3</bar><bar>4</bar><bar>5</bar>"
                                           "<barclick></barclick><barclick> \t</barclick>"
                                           "<barclick>cmd</barclick>",
                                           TEST_MAX_ELEMENTS);
    g_assert_cmpuint (o->elements->len, ==, 5);
    assert_el (o, 0, GENMON_ELEMENT_BAR, "1", NULL);
    assert_el (o, 1, GENMON_ELEMENT_BAR, "2", NULL);
    assert_el (o, 2, GENMON_ELEMENT_BAR, "3", "cmd");
    assert_el (o, 3, GENMON_ELEMENT_BAR, "4", NULL);
    assert_el (o, 4, GENMON_ELEMENT_BAR, "5", NULL);
    genmon_output_free (o);

    /* a command's own surrounding spaces are left alone */
    o = genmon_output_parse ("<txt>a</txt><txtclick> cmd </txtclick>", TEST_MAX_ELEMENTS);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "a", " cmd ");
    genmon_output_free (o);
}

static void
test_max (void)
{
    /* Test max elements allowed */
    GString *s = g_string_new (NULL);
    GenmonOutput *o;
    guint i;

    for (i = 0; i < 12; i++)
        g_string_append_printf (s, "<txt>%u</txt><txtclick>c%u</txtclick>", i, i);
    g_string_append (s, "<tool>after</tool><css>a{}</css>");
    o = genmon_output_parse (s->str, TEST_MAX_ELEMENTS);
    g_assert_cmpuint (o->elements->len, ==, TEST_MAX_ELEMENTS);
    assert_el (o, 8, GENMON_ELEMENT_TXT, "8", "c8");
    g_assert_cmpstr (o->tool, ==, "after");
    g_assert_cmpstr (o->css, ==, "a{}");
    genmon_output_free (o);
    g_string_free (s, TRUE);
}

static void
test_join (void)
{
    /* Test joining of separae CSS elements */
    GenmonOutput *o = genmon_output_parse ("<tool>one</tool><txt>t</txt><css>a{}</css><tool>two</tool><css>b{}</css>", TEST_MAX_ELEMENTS);
    g_assert_cmpstr (o->tool, ==, "one\ntwo");
    g_assert_cmpstr (o->css, ==, "a{}\nb{}");
    genmon_output_free (o);
}

static void
test_edge (void)
{
    /* Test edge case - empty content; markup inside content; <txtclick> is not <txt> */
    GenmonOutput *o = genmon_output_parse ("<txt></txt><txt><span fg='red'>r</span></txt><txtclick>c</txtclick>", TEST_MAX_ELEMENTS);
    g_assert_cmpuint (o->elements->len, ==, 2);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "", "c");
    assert_el (o, 1, GENMON_ELEMENT_TXT, "<span fg='red'>r</span>", NULL);
    genmon_output_free (o);

    /* stray closing tag before an opening one is ignored */
    o = genmon_output_parse ("</txt><txt>ok</txt>", TEST_MAX_ELEMENTS);
    assert_el (o, 0, GENMON_ELEMENT_TXT, "ok", NULL);
    genmon_output_free (o);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/parser/legacy", test_legacy);
    g_test_add_func ("/parser/plain", test_plain);
    g_test_add_func ("/parser/tool-only", test_tool_only);
    g_test_add_func ("/parser/order", test_order);
    g_test_add_func ("/parser/click-pairing", test_click_pairing);
    g_test_add_func ("/parser/imgclick", test_imgclick);
    g_test_add_func ("/parser/click-placeholder", test_click_placeholder);
    g_test_add_func ("/parser/max", test_max);
    g_test_add_func ("/parser/join", test_join);
    g_test_add_func ("/parser/edge", test_edge);
    return g_test_run ();
}
