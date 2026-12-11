// TX's paragraph-breaking engine: TeX's line_break (tex.web parts 38-39,
// sections 813-890), written in C so that it can be checked line by line against
// tex.web. C++ calls it directly (see the extern "C" below).
//
// The caller gives a paragraph as a list of nodes (boxes, glue, penalties and
// discretionaries, as TeX's horizontal list would hold them) and the paragraph
// parameters; the engine returns where each line starts and ends. Hyphenation is
// not done yet, so the result is what TeX gives for a language that has no
// hyphenation patterns.
//
// All lengths are scaled points (sp): 65536 sp = 1pt.

#ifndef TX_LINEBREAK_H
#define TX_LINEBREAK_H

#include <stdint.h>

// C++ files see these as C functions (no C++ name mangling), so they link with tx_linebreak.c.
#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t tx_scaled;

// Node types. The numbers are TeX's own (tex.web section 133 onward); the engine
// relies on their order the way TeX does: types below 9 (math_node) are
// "non-discardable", so glue right after one of them is a legal breakpoint.
#define TX_NODE_BOX      0    // a box of fixed width: a word, as XeTeX's native word node
#define TX_NODE_DISC     7    // a discretionary: empty after an explicit hyphen, or a possible hyphen
#define TX_NODE_GLUE    10    // glue: width plus stretch and shrink
#define TX_NODE_PENALTY 12    // a penalty: 10000 or more forbids a break, -10000 or less forces one

// Glue orders (tex.web section 150): normal, fil, fill, filll.
#define TX_NORMAL 0
#define TX_FIL    1
#define TX_FILL   2
#define TX_FILLL  3

typedef struct {
    tx_scaled width;
    tx_scaled stretch;
    tx_scaled shrink;
    int32_t stretch_order;
    int32_t shrink_order;
} tx_glue;

typedef struct {
    int32_t type;          // TX_NODE_...
    tx_scaled width;       // box: its width (glue uses .glue)
    tx_glue glue;          // glue only
    int32_t penalty;       // penalty only
    // Discretionary only: the width of its pre-break text, which is the hyphen that a
    // hyphenated word gets at the end of the line. 0 for the empty discretionary after
    // an explicit hyphen or dash. A discretionary with a hyphen comes from hyphenation,
    // which TeX does only on its second pass (section 866): the first pass ignores it.
    tx_scaled pre_break;
    // Hanging punctuation (pdfTeX's character protrusion), for a node where the line
    // may break (glue, penalty or discretionary): how far the line that ends here may
    // reach past the right margin (a period, comma or hyphen hangs out), and how far
    // the line that starts after this break may reach past the left margin (an opening
    // quote). The engine counts a line that long as fitting. 0 for none.
    tx_scaled right_hang;
    tx_scaled left_hang;
} tx_node;

// The parameters line_break reads (TeX's integer and glue parameters).
typedef struct {
    tx_scaled hsize;
    tx_glue left_skip, right_skip, par_fill_skip;
    int32_t pretolerance, tolerance;
    int32_t line_penalty, hyphen_penalty, ex_hyphen_penalty;
    int32_t adj_demerits, double_hyphen_demerits, final_hyphen_demerits;
    tx_scaled emergency_stretch;
    // Hanging indentation (\hangindent, \hangafter): lines after the first
    // hang_after lines (or, if hang_after < 0, the first -hang_after lines) are
    // |hang_indent| narrower. The caller shifts them right when hang_indent > 0.
    tx_scaled hang_indent;
    int32_t hang_after;
    // \parshape, widths only (the caller places each line): line l (counting from 1)
    // is par_shape_widths[l-1] wide, and lines after the last one given are as wide as
    // the last. When par_shape_count > 0, hang_indent is not used, as in TeX.
    int32_t par_shape_count;
    const tx_scaled *par_shape_widths;
    // Hanging punctuation: how far the paragraph's first line may reach past the left
    // margin (see right_hang and left_hang in tx_node).
    tx_scaled first_left_hang;
} tx_params;

// Plain TeX's values (plain.tex, and \hangafter=1 from INITEX), with \raggedright's \rightskip=0pt plus 2em when
// ragged_right is nonzero. `quad` is 1em of the body font.
void tx_plain_params(tx_params *params, tx_scaled hsize, tx_scaled quad, int ragged_right);

// One line of the result: nodes [start, end) of the caller's list. Nodes before
// `start` that belong to no line are the glue and penalties TeX discards after a
// break (section 879); the node at `end` (if any) is the break itself.
typedef struct {
    int32_t start;
    int32_t end;
} tx_line;

// TeX's badness of stretching or shrinking by t when s is available (section 108).
int32_t tx_badness(tx_scaled t, tx_scaled s);

// Break a paragraph into lines. Returns the number of lines written to `lines`,
// or -1 if there are more than max_lines (or memory ran out). As in TeX
// (section 816), a glue node at the very end of the list is dropped, and
// \parfillskip is added after a \penalty10000.
int32_t tx_line_break(const tx_node *nodes, int32_t count, const tx_params *params,
                      tx_line *lines, int32_t max_lines);

#ifdef __cplusplus
}
#endif

#endif
