// TeX's line_break, from tex.web parts 38-39 (sections 813-890). Section numbers
// are given as "§n" and refer to tex.web; notes/paragraph-breaking-exact.md
// explains each part.
//
// The one deliberate change of representation: TeX keeps the active list's widths
// as "delta nodes" between active nodes (§822-824) so that 32-bit sums cannot
// overflow. Here every active node instead stores one 64-bit offset `base`, and the
// width of the line from active node r to the current breakpoint is
//     cur_active_width = T(cur_p) + base(r)
// where T is the running total of node widths from the start of the paragraph.
// These are the same integers TeX computes, so the breaks are the same; the delta
// bookkeeping (§832, §843-844, §860-861) simply has nothing left to do.

#include "tx_linebreak.h"
#include <stdlib.h>
#include <string.h>

#define INF_BAD        10000          // §108
#define INF_PENALTY    10000          // §157
#define EJECT_PENALTY  (-10000)
#define AWFUL_BAD      07777777777    // §833: 2^30 - 1
#define MAX_HALFWORD   65535          // line_number of last_active (§820)

enum { VERY_LOOSE_FIT = 0, LOOSE_FIT = 1, DECENT_FIT = 2, TIGHT_FIT = 3 };   // §817
enum { UNHYPHENATED = 0, HYPHENATED = 1 };                                    // §819

#define NONE (-1)

// Compile with -DTX_TRACE to print the same lines as TeX's \tracingparagraphs=1
// (feasible breaks and new active nodes), for comparing the two.
#ifdef TX_TRACE
#include <stdio.h>
#endif

// ---------------------------------------------------------------------------
// §108 badness

int32_t tx_badness(tx_scaled t, tx_scaled s) {
    int64_t r;
    if (t == 0) return 0;
    if (s <= 0) return INF_BAD;
    if (t <= 7230584) r = ((int64_t)t * 297) / s;     // 297^3 = 99.94 * 2^18
    else if (s >= 1663497) r = t / (s / 297);
    else r = t;
    if (r > 1290) return INF_BAD;                      // 1290^3 < 2^31 < 1291^3
    return (int32_t)((r * r * r + 0400000) / 01000000);
}

// ---------------------------------------------------------------------------
// Plain TeX's parameters

void tx_plain_params(tx_params *p, tx_scaled hsize, tx_scaled quad, int ragged_right) {
    memset(p, 0, sizeof *p);
    p->hsize = hsize;
    p->hang_after = 1;                                     // INITEX: \hangafter=1
    if (ragged_right) p->right_skip.stretch = 2 * quad;     // \rightskip=0pt plus 2em
    p->par_fill_skip.stretch = 65536;                      // \parfillskip=0pt plus 1fil
    p->par_fill_skip.stretch_order = TX_FIL;
    p->pretolerance = 100;
    p->tolerance = 200;
    p->line_penalty = 10;
    p->hyphen_penalty = 50;
    p->ex_hyphen_penalty = 50;
    p->adj_demerits = 10000;
    p->double_hyphen_demerits = 10000;
    p->final_hyphen_demerits = 5000;
    p->emergency_stretch = 0;
}

// ---------------------------------------------------------------------------
// The engine's working state (TeX's globals for line_break, §823-834, §847)

typedef struct {               // §819 active node
    int32_t next;              // link (NONE = last_active)
    int32_t type;              // UNHYPHENATED or HYPHENATED
    int32_t fitness;
    int32_t line_number;
    int32_t passive;           // break_node (NONE = the start of the paragraph)
    int64_t total_demerits;
    int64_t base[6];           // see the note at the top of the file
} active_node;

typedef struct {               // §821 passive node
    int32_t cur_break;         // index of the break node; m = the end of the paragraph
    int32_t prev_break;
} passive_node;

typedef struct {
    const tx_params *p;
    tx_node *nodes;            // the paragraph, with \penalty10000 \parfillskip added (§816)
    int32_t m;                 // number of nodes; index m stands for TeX's null
    int64_t (*total)[6];       // total[i] = widths of nodes 0..i-1 (T above)

    active_node *act;  int32_t act_count, act_cap;
    passive_node *pas; int32_t pas_count, pas_cap;
    int32_t first_active;      // link(active)

    int64_t background[6];     // §827
    int64_t break_width[6];    // §823
    int64_t minimal_demerits[4];               // §833
    int64_t minimum_demerits;
    int32_t best_place[4], best_pl_line[4];
    int32_t threshold;                         // §828
    int second_pass, final_pass;
    int32_t easy_line;                         // §847
    int32_t last_special_line;
    tx_scaled first_width, second_width;
    const tx_scaled *par_shape;                // \parshape widths, or NULL
    tx_scaled line_width;
    tx_scaled disc_width;                      // §869: pre-break width while trying a discretionary
    int failed;                                // out of memory
} engine;

static int32_t new_active(engine *e) {
    if (e->act_count == e->act_cap) {
        int32_t cap = e->act_cap ? 2 * e->act_cap : 64;
        active_node *a = realloc(e->act, (size_t)cap * sizeof *a);
        if (!a) { e->failed = 1; return NONE; }
        e->act = a; e->act_cap = cap;
    }
    return e->act_count++;
}

static int32_t new_passive(engine *e) {
    if (e->pas_count == e->pas_cap) {
        int32_t cap = e->pas_cap ? 2 * e->pas_cap : 64;
        passive_node *a = realloc(e->pas, (size_t)cap * sizeof *a);
        if (!a) { e->failed = 1; return NONE; }
        e->pas = a; e->pas_cap = cap;
    }
    return e->pas_count++;
}

// Only boxes and discretionaries can come before a legal glue break (§148: types
// below math_node are non-discardable).
static int non_discardable(const tx_node *n) { return n->type < 9; }

// ---------------------------------------------------------------------------
// §837-842 Compute the values of break_width

static void compute_break_width(engine *e, int32_t cur_p, int32_t break_type) {
    int32_t s = cur_p;
    for (int k = 0; k < 6; k++) e->break_width[k] = e->background[k];
    if (break_type > UNHYPHENATED && cur_p != e->m) {
        // §840 a discretionary. TX's have no post-break or replacement text, so the
        // nodes after it may be discarded too. (TeX adds disc_width to break_width
        // here because it added it to active_width before try_break; TX adds it only
        // to the widths try_break measures, so neither needs it.)
        s = cur_p + 1;
    }
    while (s < e->m) {
        const tx_node *n = &e->nodes[s];
        if (n->type == TX_NODE_GLUE) {                       // §838
            e->break_width[0] -= n->glue.width;
            e->break_width[1 + n->glue.stretch_order] -= n->glue.stretch;
            e->break_width[5] -= n->glue.shrink;
        } else if (n->type == TX_NODE_PENALTY) {
            // do nothing
        } else {
            break;                                           // a box or a discretionary
        }
        s++;
    }
}

// ---------------------------------------------------------------------------
// §829 try_break

static void try_break(engine *e, int32_t cur_p, int32_t pi, int32_t break_type) {
    const tx_params *p = e->p;
    int32_t r, prev_r = NONE, old_l = 0, l;
    int no_break_yet = 1;
    int64_t caw[6];                    // cur_active_width
    int64_t shortfall, d;
    int32_t b, fit_class;
    int artificial_demerits, node_r_stays_active;

    // §831 Make sure that pi is in the proper range
    if (pi >= INF_PENALTY) return;
    if (pi <= -INF_PENALTY) pi = EJECT_PENALTY;

    for (;;) {
        r = (prev_r == NONE) ? e->first_active : e->act[prev_r].next;
        // §832 (no delta nodes here)

        // §835 If a line number class has ended, create new active nodes for the
        // best feasible breaks in that class; then return if r = last_active,
        // otherwise compute the new line width
        l = (r == NONE) ? MAX_HALFWORD : e->act[r].line_number;
        if (l > old_l) {
            if (e->minimum_demerits < AWFUL_BAD && (old_l != e->easy_line || r == NONE)) {
                // §836 Create new active nodes for the best feasible breaks just found
                if (no_break_yet) { no_break_yet = 0; compute_break_width(e, cur_p, break_type); }
                // §843 (the delta node is replaced by each node's `base`)
                if (llabs((int64_t)p->adj_demerits) >= AWFUL_BAD - e->minimum_demerits)
                    e->minimum_demerits = AWFUL_BAD - 1;
                else
                    e->minimum_demerits += llabs((int64_t)p->adj_demerits);
                for (fit_class = VERY_LOOSE_FIT; fit_class <= TIGHT_FIT; fit_class++) {
                    if (e->minimal_demerits[fit_class] <= e->minimum_demerits) {
                        // §845 Insert a new active node from best_place[fit_class] to cur_p
                        int32_t q = new_passive(e), a;
                        if (q == NONE) return;
                        e->pas[q].cur_break = cur_p;
                        e->pas[q].prev_break = e->best_place[fit_class];
                        a = new_active(e);
                        if (a == NONE) return;
                        e->act[a].passive = q;
                        e->act[a].line_number = e->best_pl_line[fit_class] + 1;
                        e->act[a].fitness = fit_class;
                        e->act[a].type = break_type;
                        e->act[a].total_demerits = e->minimal_demerits[fit_class];
                        for (int k = 0; k < 6; k++)
                            e->act[a].base[k] = e->break_width[k] - e->total[cur_p][k];
                        e->act[a].next = r;
                        if (prev_r == NONE) e->first_active = a; else e->act[prev_r].next = a;
                        prev_r = a;
#ifdef TX_TRACE
                        printf("@@%d: line %d.%d%s t=%lld -> @@%d\n", q + 1, e->act[a].line_number - 1, fit_class,
                               break_type == HYPHENATED ? "-" : "", (long long)e->act[a].total_demerits,
                               e->pas[q].prev_break + 1);
#endif
                    }
                    e->minimal_demerits[fit_class] = AWFUL_BAD;
                }
                e->minimum_demerits = AWFUL_BAD;
                // §844 (no delta node needed)
            }
            if (r == NONE) return;
            // §850 Compute the new line width
            if (l > e->easy_line) {
                e->line_width = e->second_width;
                old_l = MAX_HALFWORD - 1;
            } else {
                old_l = l;
                if (l > e->last_special_line) e->line_width = e->second_width;
                else if (e->par_shape == NULL) e->line_width = e->first_width;
                else e->line_width = e->par_shape[l - 1];       // mem[par_shape_ptr+2l].sc
            }
        }

        // §851 Consider the demerits for a line from r to cur_p; deactivate node r
        // if it should no longer be active; then goto continue if a line from r to
        // cur_p is infeasible, otherwise record a new feasible break
        for (int k = 0; k < 6; k++) caw[k] = e->total[cur_p][k] + e->act[r].base[k];
        caw[0] += e->disc_width;               // §869: the hyphen, if the line ends here
        // Hanging punctuation, as pdfTeX does it: what may hang into the margins at
        // the two ends of this line is not counted in its width.
        {
            int32_t q = e->act[r].passive;
            if (q == NONE) caw[0] -= p->first_left_hang;
            else if (e->pas[q].cur_break < e->m) caw[0] -= e->nodes[e->pas[q].cur_break].left_hang;
            if (cur_p < e->m) caw[0] -= e->nodes[cur_p].right_hang;
        }
        artificial_demerits = 0;
        shortfall = (int64_t)e->line_width - caw[0];
        if (shortfall > 0) {
            // §852 badness for stretching
            if (caw[2] != 0 || caw[3] != 0 || caw[4] != 0) {
                b = 0; fit_class = DECENT_FIT;          // infinite stretch
            } else if (shortfall > 7230584 && caw[1] < 1663497) {
                b = INF_BAD; fit_class = VERY_LOOSE_FIT;
            } else {
                b = tx_badness((tx_scaled)shortfall, (tx_scaled)caw[1]);
                if (b > 12) fit_class = (b > 99) ? VERY_LOOSE_FIT : LOOSE_FIT;
                else fit_class = DECENT_FIT;
            }
        } else {
            // §853 badness for shrinking
            if (-shortfall > caw[5]) b = INF_BAD + 1;
            else b = tx_badness((tx_scaled)(-shortfall), (tx_scaled)caw[5]);
            fit_class = (b > 12) ? TIGHT_FIT : DECENT_FIT;
        }

        if (b > INF_BAD || pi == EJECT_PENALTY) {
            // §854 Prepare to deactivate node r, and goto deactivate unless there is
            // a reason to consider lines of text from r to cur_p
            if (e->final_pass && e->minimum_demerits == AWFUL_BAD &&
                e->act[r].next == NONE && prev_r == NONE)
                artificial_demerits = 1;      // set demerits zero, this break is forced
            else if (b > e->threshold) goto deactivate;
            node_r_stays_active = 0;
        } else {
            prev_r = r;
            if (b > e->threshold) continue;
            node_r_stays_active = 1;
        }

        // §855 Record a new feasible break
        if (artificial_demerits) {
            d = 0;
        } else {
            // §859 Compute the demerits, d, from r to cur_p
            d = (int64_t)p->line_penalty + b;
            if (llabs(d) >= 10000) d = 100000000; else d = d * d;
            if (pi != 0) {
                if (pi > 0) d += (int64_t)pi * pi;
                else if (pi > EJECT_PENALTY) d -= (int64_t)pi * pi;
            }
            if (break_type == HYPHENATED && e->act[r].type == HYPHENATED) {
                if (cur_p != e->m) d += p->double_hyphen_demerits;
                else d += p->final_hyphen_demerits;
            }
            if (abs(fit_class - e->act[r].fitness) > 1) d += p->adj_demerits;
        }
#ifdef TX_TRACE
        printf("@ via @@%d b=", e->act[r].passive + 1);
        if (b > INF_BAD) printf("*"); else printf("%d", b);
        printf(" p=%d d=", pi);
        if (artificial_demerits) printf("*\n"); else printf("%lld\n", (long long)d);
#endif
        d += e->act[r].total_demerits;
        if (d <= e->minimal_demerits[fit_class]) {
            e->minimal_demerits[fit_class] = d;
            e->best_place[fit_class] = e->act[r].passive;
            e->best_pl_line[fit_class] = l;
            if (d < e->minimum_demerits) e->minimum_demerits = d;
        }
        if (node_r_stays_active) continue;     // prev_r has been set to r

    deactivate:
        // §860 Deactivate node r
        if (prev_r == NONE) e->first_active = e->act[r].next;
        else e->act[prev_r].next = e->act[r].next;
    }
}

// ---------------------------------------------------------------------------
// §815 line_break

int32_t tx_line_break(const tx_node *input, int32_t count, const tx_params *p,
                      tx_line *lines, int32_t max_lines) {
    engine e;
    int32_t n = count, best_bet = NONE, line_count = 0, result = -1;
    memset(&e, 0, sizeof e);
    e.p = p;

    // §816 Get ready to start line breaking: a final glue becomes \penalty10000
    // (here: is dropped, and the penalty added), then \parfillskip.
    if (n > 0 && input[n - 1].type == TX_NODE_GLUE) n--;
    e.m = n + 2;
    e.nodes = calloc((size_t)e.m, sizeof *e.nodes);
    e.total = calloc((size_t)e.m + 1, sizeof *e.total);
    if (!e.nodes || !e.total) goto finish;
    if (n > 0) memcpy(e.nodes, input, (size_t)n * sizeof *e.nodes);
    e.nodes[n].type = TX_NODE_PENALTY;
    e.nodes[n].penalty = INF_PENALTY;
    e.nodes[n + 1].type = TX_NODE_GLUE;
    e.nodes[n + 1].glue = p->par_fill_skip;

    // The running totals (TeX adds these to active_width as it goes, §866-868).
    for (int32_t i = 0; i < e.m; i++) {
        const tx_node *q = &e.nodes[i];
        for (int k = 0; k < 6; k++) e.total[i + 1][k] = e.total[i][k];
        if (q->type == TX_NODE_BOX) {
            e.total[i + 1][0] += q->width;
        } else if (q->type == TX_NODE_GLUE) {
            e.total[i + 1][0] += q->glue.width;
            e.total[i + 1][1 + q->glue.stretch_order] += q->glue.stretch;
            e.total[i + 1][5] += q->glue.shrink;       // §826: TX glue never shrinks infinitely
        }
    }

    // §827 background = \leftskip + \rightskip
    e.background[0] = (int64_t)p->left_skip.width + p->right_skip.width;
    e.background[1 + p->left_skip.stretch_order] += p->left_skip.stretch;
    e.background[1 + p->right_skip.stretch_order] += p->right_skip.stretch;
    e.background[5] = (int64_t)p->left_skip.shrink + p->right_skip.shrink;

    // §834
    e.minimum_demerits = AWFUL_BAD;
    for (int k = 0; k < 4; k++) e.minimal_demerits[k] = AWFUL_BAD;
    // §848 Get ready to start: line widths for \parshape or \hangindent
    // (\looseness=0, so easy_line = last_special_line)
    e.par_shape = NULL;
    if (p->par_shape_count > 0 && p->par_shape_widths != NULL) {
        // §848: last_special_line = info(par_shape_ptr) - 1; second_width is the
        // last line's width, used for every line after it.
        e.par_shape = p->par_shape_widths;
        e.last_special_line = p->par_shape_count - 1;
        e.second_width = p->par_shape_widths[p->par_shape_count - 1];
        e.first_width = e.second_width;              // not used with \parshape
    } else if (p->hang_indent == 0) {
        e.last_special_line = 0;
        e.first_width = p->hsize;
        e.second_width = p->hsize;
    } else {
        // §849
        tx_scaled h = p->hang_indent < 0 ? -p->hang_indent : p->hang_indent;
        e.last_special_line = p->hang_after < 0 ? -p->hang_after : p->hang_after;
        if (p->hang_after < 0) {
            e.first_width = p->hsize - h;
            e.second_width = p->hsize;
        } else {
            e.first_width = p->hsize;
            e.second_width = p->hsize - h;
        }
    }
    e.easy_line = e.last_special_line;

    // §863 Find optimal breakpoints
    e.threshold = p->pretolerance;
    if (e.threshold >= 0) { e.second_pass = 0; e.final_pass = 0; }
    else { e.threshold = p->tolerance; e.second_pass = 1; e.final_pass = (p->emergency_stretch <= 0); }
    for (;;) {
        int32_t cur_p, prev_p, a;
        if (e.threshold > INF_BAD) e.threshold = INF_BAD;
        // (Hyphenation would be initialised here on the second pass.)

        // §864 Create an active breakpoint representing the beginning of the paragraph
        e.act_count = 0; e.pas_count = 0;
        a = new_active(&e);
        if (a == NONE) goto finish;
        e.act[a].type = UNHYPHENATED;
        e.act[a].fitness = DECENT_FIT;
        e.act[a].next = NONE;
        e.act[a].passive = NONE;
        e.act[a].line_number = 1;              // prev_graf + 1
        e.act[a].total_demerits = 0;
        for (int k = 0; k < 6; k++) e.act[a].base[k] = e.background[k] - e.total[0][k];
        e.first_active = a;

        cur_p = 0; prev_p = 0;                 // glue at the beginning is not a legal breakpoint
        while (cur_p < e.m && e.first_active != NONE) {
            // §866 Call try_break if cur_p is a legal breakpoint
            const tx_node *q = &e.nodes[cur_p];
            switch (q->type) {
            case TX_NODE_GLUE:                 // §868
                if (non_discardable(&e.nodes[prev_p])) try_break(&e, cur_p, 0, UNHYPHENATED);
                break;
            case TX_NODE_PENALTY:
                try_break(&e, cur_p, q->penalty, UNHYPHENATED);
                break;
            case TX_NODE_DISC:                 // §869
                if (q->pre_break == 0) {
                    try_break(&e, cur_p, p->ex_hyphen_penalty, HYPHENATED);
                } else if (e.second_pass) {
                    // A hyphen from hyphenation, which TeX tries only on the second
                    // pass (§866: "if second_pass and auto_breaking then try to
                    // hyphenate the following word").
                    e.disc_width = q->pre_break;
                    try_break(&e, cur_p, p->hyphen_penalty, HYPHENATED);
                    e.disc_width = 0;
                }
                break;
            default:                           // a box
                break;
            }
            if (e.failed) goto finish;
            prev_p = cur_p;
            cur_p++;
        }
        if (cur_p == e.m) {
            // §873 Try the final line break at the end of the paragraph, and goto
            // done if the desired breakpoints have been found
            try_break(&e, e.m, EJECT_PENALTY, HYPHENATED);
            if (e.failed) goto finish;
            if (e.first_active != NONE) {
                // §874 Find an active node with fewest demerits
                int64_t fewest_demerits = AWFUL_BAD;
                for (int32_t r = e.first_active; r != NONE; r = e.act[r].next) {
                    if (e.act[r].total_demerits < fewest_demerits) {
                        fewest_demerits = e.act[r].total_demerits;
                        best_bet = r;
                    }
                }
                break;                          // looseness = 0: done
            }
        }
        // §865 Clean up the memory by removing the break nodes (the pools are reset above)
        if (!e.second_pass) {
            e.threshold = p->tolerance; e.second_pass = 1; e.final_pass = (p->emergency_stretch <= 0);
        } else {
            e.background[1] += p->emergency_stretch; e.final_pass = 1;
        }
    }

    // §877-879 post_line_break: follow the chosen breaks from the beginning
    {
        int32_t count_breaks = 0, q, start = 0;
        int32_t *breaks;
        for (q = e.act[best_bet].passive; q != NONE; q = e.pas[q].prev_break) count_breaks++;
        if (count_breaks > max_lines) goto finish;
        breaks = malloc((size_t)count_breaks * sizeof *breaks);
        if (!breaks) goto finish;
        {
            int32_t i = count_breaks;
            for (q = e.act[best_bet].passive; q != NONE; q = e.pas[q].prev_break) breaks[--i] = e.pas[q].cur_break;
        }
        for (int32_t i = 0; i < count_breaks; i++) {
            int32_t brk = breaks[i], end;
            // §881 Modify the end of the line: a glue break becomes \rightskip (so the
            // glue itself is not in the line); a penalty or discretionary stays in
            // the line; the end of the paragraph keeps \penalty10000 \parfillskip,
            // which the caller never sees.
            if (brk == e.m) end = n;
            else if (e.nodes[brk].type == TX_NODE_GLUE) end = brk;
            else end = brk + 1;
            if (end > n) end = n;
            lines[line_count].start = start;
            lines[line_count].end = end;
            line_count++;
            // §879 Prune unwanted nodes at the beginning of the next line: glue and
            // penalties go, up to the first box or discretionary, or the next break.
            start = (brk == e.m) ? n : brk + 1;
            if (i + 1 < count_breaks) {
                while (start < e.m && start != breaks[i + 1] &&
                       (e.nodes[start].type == TX_NODE_GLUE || e.nodes[start].type == TX_NODE_PENALTY))
                    start++;
                if (start > n) start = n;
            }
        }
        free(breaks);
        result = line_count;
    }

finish:
    free(e.nodes);
    free(e.total);
    free(e.act);
    free(e.pas);
    return result;
}
