# tex.web overview (for project TX)

> **For the paragraph breaker, hyphenation and node/glue structures, use `paragraph-breaking-exact.md`**: it was written from a full line-by-line read of §813-966 and has exact section and line numbers. This overview is the broader survey, and its inline section numbers for sub-steps of line breaking are approximate.

Source: `tex.web`, TeX version 3.141592653 (WEB literate Pascal), 25,010 lines, 1,380 numbered sections in 55 "parts".
`§N` = WEB section number (the number TeX's own documentation and index use). `L` = line in our tex.web.
Section numbers were computed by counting `@ `, `@*` and bare `@` starts; line numbers are exact.
**Accuracy note:** line numbers and the appendix section numbers were computed by script. Section numbers quoted inline for sub-steps (e.g. §835-845, §867, §873, §890, §898-899) were estimated from chunk order and may be off by a few; land via the chunk name or line number, then adjust. Statements about details I did not open (e.g. pass-2 inter-atom table contents, insertion handling, the exact order of §1008-1010) come from my general knowledge of TeX.

## 0. How the file is organised

The file is Pascal interleaved with prose and macros. Code is written as named chunks, `@<Chunk name@>=`, which are referenced from other chunks. So the code is in pieces, and you find it by searching for the chunk name, not by reading top to bottom. Search for `@<Chunk name...@>=` to find a definition.

Conventions: `|code|` in comments, `@d` for macros, `@p` for plain Pascal, `stat ... tats` for statistics code and `init ... tini` for INITEX-only code. All memory is a single array `mem` indexed by "pointers", and every size is a compile-time constant (`mem_max=30000`, `font_max=75`, `trie_size=8000`, etc., §11 L390-451).

### Part map

| Part | Title | Lines | Relevance to TX |
|---|---|---|---|
| 1-6 | Intro, chars, I/O, strings, printing, errors | 95-2143 | Pascal-portability scaffolding. Mostly discard. |
| 7 | Arithmetic with scaled dimensions | 2144 | **Core.** `scaled` = integer in sp (1pt = 65536sp). `badness` §108, `x_over_n`, `xn_over_d`, `round_decimals`. |
| 8-9 | Packed data, dynamic memory | 2375, 2516 | `mem` array, `get_node`/`free_node`/`get_avail` (§120-130). Replace with malloc or arenas. |
| 10 | Data structures for boxes and friends | 2828 | **Core.** Node types, see section 1. |
| 11 | Memory layout | 3306 | Fixed locations of list heads (`temp_head`, `page_head`, `contrib_head`, `active`, ...), §162. |
| 12-14 | Display, destroy, copy boxes | 3517-4047 | `show_box` §198, `flush_node_list` §202, `copy_node_list` §204. Useful for debugging. |
| 15-16 | Command codes, semantic nest | 4048, 4220 | Mode stack: `mode`, `prev_graf`, `space_factor`, `push_nest` (§211-219). |
| 17-19 | eqtb (table of equivalents), hash, save stack | 4444-6150 | All TeX parameters and grouping (§220-288). Defaults and paragraph/global parameters live here. See section 8. |
| 20-29 | Token lists, input stack, scanner, expansion, conditionals, file names | 6151-10414 | The TeX *macro language*. Largely **not needed** if TX is WYSIWYG with dialogs. |
| 30 | Font metric data (TFM) | 10415 | **Core.** §539-582. `font_info` array, `char_info`, `char_width`, lig/kern programs. |
| 31-32 | DVI format and shipping pages out | 11324, 11818 | Output. `hlist_out` §619, `vlist_out` §629, `ship_out` §638. TX would draw instead of writing DVI. |
| 33 | Packaging | 12811 | **Core.** `hpack` §649, `vpackage` §668. |
| 34-36 | Math data, subroutines, typesetting | 13329-15107 | `mlist_to_hlist` §726 and the `make_*` routines. |
| 37 | Alignment (`\halign`, `\valign`) | 15108 | Tables. Complicated and tied to the token machinery. Defer. |
| 38-39 | **Breaking paragraphs into lines** | 15997-17456 | **The heart.** `line_break` §815, `try_break` §829, `post_line_break` §877. |
| 40-43 | Hyphenation (pre/post, Liang patterns, trie build) | 17457-18849 | `hyphenate` §895, `reconstitute` §906, `new_patterns` §960, `init_trie` §966. |
| 44-45 | Vertical breaking and the page builder | 18850-19976 | `vert_break` §970, `vsplit` §977, `build_page` §994, `fire_up` §1012. |
| 46 | Chief executive | 19977 | `main_control` §1030, the big switch, with the inner character loop §1034-1040. |
| 47-49 | Building boxes/lists, math lists, mode-independent | 20502-23735 | Command handlers (`new_graf` §1091, `\par` handling, `box_end` §1075, etc.). Mostly consumers of the nodes in parts 10-45. |
| 50-52 | Dump/undump, main program, debugging | 23736-24528 | Format files, startup. Discard. |
| 53 | Extensions (`\write`, `\special`, whatsits) | 24529 | Shows how to add node types, §1340ff. A model for TX's custom hooks. |

## 1. Boxes and glue (Part 10, §133-161; L2828-3305)

TeX lists are singly linked lists of nodes (`link` field). The first word of a node holds `link`, `type` and `subtype`.

- **char_node**, §134: one word, with no `type` field. It is told apart by its address (`is_char_node(p) = p >= hi_mem_min`). It holds `font` and `character`. These are the most common nodes, so they are made as small as possible. They exist only in horizontal lists.
- **hlist_node = 0 / vlist_node = 1**, §135-136: box nodes, 7 words. They hold `width`, `depth`, `height`, `shift_amount`, `list_ptr` and a glue setting (`glue_set` ratio, `glue_sign` = normal/stretching/shrinking, `glue_order` = normal/fil/fill/filll).
- **rule_node = 2**, §138: a black rectangle. A "running" dimension is `null_flag` = -2^30, meaning it extends to the enclosing box.
- **ins_node = 3** (insertions/footnotes), **mark_node = 4**, **adjust_node = 5** (`\vadjust`), §140-142.
- **ligature_node = 6**, §143: a fabricated char plus `lig_ptr`, the list of the original characters. It is kept so the original characters can still be hyphenated or displayed.
- **disc_node = 7**, §145: discretionary break with `pre_break`, `post_break` and `replace_count`. This is how hyphen points and `\-` are represented.
- **whatsit_node = 8**: extension hook.
- **math_node = 9**: marks the start and end of in-line math, with `\mathsurround` width.
- **glue_node = 10**, §148: points to a shared, ref-counted **glue spec** (§150: `width`, `stretch`, `shrink`, `stretch_order`, `shrink_order`). The glue node's `subtype` says which parameter it came from, or whether it is leaders.
- **kern_node = 11**, §155 (`explicit` / `acc_kern` / font kern), **penalty_node = 12**, §157 (`inf_penalty` = 10000, `eject_penalty` = -10000), **unset_node = 13** (alignment).
- Type ordering matters. A break at glue is legal only if the previous node has `type < math_node` (`precedes_break`, §148). After a break, nodes of type `>= math_node` are discarded (`non_discardable`).
- All widths are `scaled` integers (sp), so TeX output is **deterministic and platform-independent**.
- Infinite glue has four orders (finite, `fil`, `fill`, `filll`). Totals are kept in 4 stretch accumulators and 1 shrink accumulator.

### Packaging: `hpack` and `vpackage` (Part 33; §649, §668)

`hpack(list, w, exactly|additional)` runs through the list once. It sums the natural width and takes max height/depth. It also accumulates `total_stretch[0..3]` and `total_shrink[0..3]`, and moves `\vadjust`/`\insert` material out. It then sets `glue_set = x / total_stretch[o]` (or `-x/total_shrink[o]`) for the highest nonzero order `o`.

It reports `Underfull`/`Loose`/`Overfull`/`Tight` through `hbadness` and `hfuzz`. This check lives in the `hpack` code in §657-667.
`vpackage` is the same idea for vertical lists. Glue is set using floating point (`glue_ratio`), so rounding differences between machines affect only the drawn positions of glue, not the break decisions (see the note at §109).

### Badness, §108 (L2337)

`badness(t, s) ≈ 100·(t/s)^3`, computed in integers:

```
t=0 → 0;  s<=0 → inf_bad(10000)
r = t*297 div s   (with guards for large t/s)
r > 1290 → inf_bad
else (r^3 + 2^17) div 2^18
```

The integer method is specified exactly so that all implementations break lines identically.

## 2. The line-breaking algorithm (Parts 38-39, §813-890; L15997-17456)

This is the Knuth-Plass algorithm, an optimal-fit shortest-path search over feasible breakpoints. Everything else in TX hangs off it. It is a **dynamic program over breakpoints**, not greedy.

### Inputs

The hlist starts at `link(head)` (moved to `temp_head`). `line_break` first replaces a trailing glue with `\penalty10000` and appends `\parfillskip` (§816). Per-paragraph inputs come from eqtb: `\hsize`, `\parindent` (already an hbox in the list), `\leftskip`/`\rightskip`, `\parshape`, hanging indent (§848-849), `\looseness`, `\pretolerance`, `\tolerance`, `\emergencystretch`, `\linepenalty`, `\hyphenpenalty`, `\exhyphenpenalty`, `\adjdemerits`, `\doublehyphendemerits`, `\finalhyphendemerits`, `\clubpenalty`/`\widowpenalty`, etc.

### Core data structures

- **Active node** (3 words, §846): `link`, `break_node` (points to a passive node), `line_number`, `fitness` (very_loose=0, loose=1, decent=2, tight=3), `type` (hyphenated or not), `total_demerits`.
- **Passive node** (2 words, §847): `cur_break` (position in the hlist), `prev_break` (the best predecessor), `serial`.
- **Delta node** (7 words, §843): sits between active nodes. It holds the difference of "width up to here" between adjacent active nodes. It carries six numbers: natural width, stretch at orders 0..3, and shrink. This lets TeX keep `active_width[1..6]` incrementally and never store prefix sums, which avoids overflow.
- The active list is ordered by line number. All line numbers above `easy_line` are treated as equivalent, so one active node per fitness class is enough when all later lines share a width.

### Main loop (§863 L16986, §866 L17066)

1. Pass 1 uses `\pretolerance`, with no hyphenation. If it fails, pass 2 uses `\tolerance` and tries hyphenation. If that fails, pass 3 (the "final pass") adds `\emergencystretch` to the stretch and permits overfull boxes as a last resort (§863; the "artificial_demerits" case in §854).
2. Scan `cur_p` along the hlist. Characters just add width (the inner loop at §867 is streamlined for speed). Glue is a legal breakpoint if the previous node is `precedes_break` (§866, §868), and its width, stretch and shrink are added afterwards. Penalties, discretionaries, kerns that are followed by glue, and math nodes also call `try_break`. The end of the paragraph is a forced break (eject_penalty, §873).
3. On pass 2, on a glue node, it tries to hyphenate the next word (§894-899, "Try to hyphenate the following word", L17512ff).

### `try_break(pi, break_type)` §829 (L16364)

For each active node `r`, from the oldest:

- `shortfall = line_width - cur_active_width[1]`. If positive, the line must stretch and `b = badness(shortfall, stretch[0])` (infinite stretch at any `fil` order gives `b=0`). Otherwise it shrinks, and if `-shortfall > shrink` then `b = inf_bad+1` (§852-853).
- Fitness class: stretching `b>99` → very_loose, `b>12` → loose, shrinking `b>12` → tight, otherwise decent (§852-853).
- If `b > threshold` (or the break is forced), `r` is deactivated (§860, delta nodes are merged). Otherwise it is a feasible break.
- **Demerits** (§859, L16900):
  ```
  d = (line_penalty + b)^2        (100000000 if |line_penalty+b| >= 10000)
  if pi > 0:  d += pi^2    elif pi > eject_penalty: d -= pi^2
  if both this break and r's break are hyphenated:
        d += double_hyphen_demerits  (or final_hyphen_demerits at paragraph end)
  if |fit_class - fitness(r)| > 1:  d += adj_demerits
  d += total_demerits(r)
  ```
- For each fitness class, and each line-number class, it remembers the best `r`. It then creates new active and passive nodes for the winners (§835-845). The `break_width` computation (§837-841) accounts for the discarded nodes after the break (glue, penalties and kerns), plus a disc break's pre/post text.

### Finishing

- §874-875: at `cur_p = null`, pick the active node with fewest total demerits (`best_bet`). If `\looseness != 0`, look for the node with the right number of lines (§875, L17221).
- `post_line_break` §877 (L17260): reverse the passive chain, then for each line cut the list at the break. It turns a chosen disc into its literal pre/post text (§882-884), inserts `\rightskip` (§881, L17341), discards glue and penalty nodes at the start of the next line (§879), prepends `\leftskip` and the indent, `hpack`s each line `exactly` to the line width (§880 L17333), and appends inter-line glue. It adds `\clubpenalty`, `\widowpenalty` and `\interlinepenalty` penalties between lines (§890).
- The line boxes are then appended to the enclosing vlist, where `\baselineskip`/`\lineskip` are applied (`append_to_vlist`, §679).

### Complexity (matters for the "recompute on every keystroke" requirement)

- The scan is O(n) in nodes, times the number of active nodes at each breakpoint. With a width limit, that number is bounded by about (tolerance range) × (fitness classes), so it is **roughly linear** in paragraph length in practice, not quadratic.
- The structure is amenable to incremental work. Active nodes before the edit point depend only on the text before it, and TeX stores that prefix state (passive nodes, delta values) in memory. A paragraph editor could cache the passive and active lists per breakpoint and restart from the last breakpoint before the edit. This is **not in tex.web**, and it is an obvious design for TX. Once a recomputed breakpoint's active set equals the old one, the later results can be reused (every later decision then depends only on the same state).
- The inner loop (character-width accumulation, §867, and the `try_break` arithmetic) is plain integer code, a good fit for C and trivially fast for paragraphs of normal length. Assembly is probably unnecessary. Profile first.

## 3. Hyphenation (Parts 40-43, §891-966; L17457-18849)

- **Where it hooks in:** pass 2 only, at each glue node, `§894` "Try to hyphenate the following word" (L17512ff). It scans forward to find `ha`, the node where a candidate word starts, skipping non-letters (§896). It then collects letters into `hc[1..hn]` (§897 L17596), requiring a language and the minimums `\lefthyphenmin`/`\righthyphenmin` (`l_hyf`, `r_hyf`). It checks what follows the word (§899), then calls `hyphenate` (§895 L17558).
- **`hyphenate`:** (a) look the word up in the exceptions dictionary, a hash table of `\hyphenation` words (§930-934), with `new_hyph_exceptions` §934 L18265. If not found, (b) run Liang's patterns over `0 hc[1..hn] 0` (§923, "Find hyphen locations for the word in |hc|"). A pattern match does `hyf[j] = max(hyf[j], n_i)`, and a hyphen is allowed where `hyf[j]` is odd (§919ff). Then (c) *reconstitute* the word (§903, L17717): rebuild ligatures and kerns around each new discretionary, so that fi/fl ligatures and kerns survive the break (`reconstitute` §906, L17786, the most intricate piece), and insert `disc_node`s into the hlist.
- **Pattern storage:** a packed trie (§921-922) with `trie_link`, `trie_char`, `trie_op`; `hyf_distance`/`hyf_num`/`hyf_next` encode the "ops" so that one byte per trie entry suffices. It is built from `\patterns` (§960 `new_patterns` L18727, inserting into a linked trie first, §961, then compressed: `compress_trie` §949, `first_fit` §953, `trie_pack` §957, `init_trie` §966 L18837). A first-fit packing algorithm, so the trie is small and fast to query.
- **TX takeaways:** the pattern data is plain data, so it can be loaded from existing TeX hyphenation pattern files (`hyphen.tex` and so on) without the primitives. Pass 2 happens only when pass 1 fails, so many paragraphs never hyphenate at all. Cache hyphenation results per word, since a word's hyphenation never changes.

## 4. Fonts and character handling (Part 30, §539-582)

- A font is a TFM file read into one big `font_info` array (§549, L10717, `read_font_info` §560 L10911). Per character: width, height, depth, italic correction, plus a **lig/kern program** (a little state machine, §545-557) that supplies ligatures (`ff`→ff, `fi`) and kerning, and boundary-character handling.
- Font parameters (§547): slant, space, space_stretch, space_shrink, x_height, quad, extra_space. Interword glue is made from these unless `\spaceskip`/`\xspaceskip` are set, and `space_factor` modifies it (§1041-1044, `app_space` §1043 L20359). Space factors: 1000 default, higher after punctuation (sf codes in eqtb).
- `main_control`'s character loop (§1034 L20132 and §1036-1040) does ligature/kern processing **as characters arrive**. This is the state machine you would call per typed character. It handles boundary chars, `\noboundary`, discretionaries after explicit hyphens, and appends a char node, lig node or kern.
- **TX implication:** TeX needs TFM metrics, not the glyph outlines. For a Mac app we either read TFMs (Computer Modern etc.), or build equivalent metrics from system fonts, which would lose TeX's lig/kern programs unless converted from OpenType GPOS/GSUB. This is a major design decision. Rendering needs a separate step from TFM (for example PostScript Type1 or OpenType versions of CM).

## 5. Page building (Parts 44-45, §967-1028; L18850-19976)

- **`vert_break(p, h, d)`** §970 L18914: finds the best break in a vlist for height `h`. It walks the list, tracking `cur_height`, `prev_dp`, and the stretch/shrink totals (`active_height[1..6]`). At each legal break (glue after a non-discardable, or a penalty or kern) it computes `b` (`badness` against the remaining space, `awful_bad` if overfull, `deplorable` = 100000 if infinitely bad, §974 L18985), then `b+pi` when `b < inf_bad`, taking the **minimum cost** (ties favour later). It stops at overfull or a forced break (`eject_penalty`). `prune_page_top` §968 discards glue/penalties after the break and inserts `\splittopskip`.
- **`build_page`** §994 L19416: the online version. `contrib_head` holds new material (just-finished paragraphs/lines). It moves each node to the current page (§997), discarding leading glue until a box appears (§1001), freezing `\vsize`/`\maxdepth` as `page_goal` at the first box (§1001, with `\topskip` adjustment), accumulating `page_so_far` (with 6 registers just as in line breaking), and handling insertions (§1008-1010: footnote boxes use the `\skip`, `\count`, `\dimen` registers `n`).
  At each legal breakpoint (§1005, L19558-19563) it calculates the cost `c = b + pi + insert_penalties` (or `deplorable` or `awful_bad`) and records `best_page_break` if `c <= least_page_cost`. When `c = awful_bad` or `pi <= eject_penalty` the page is "fired" (§1005-1012).
- **`fire_up`** §1012 L19709: breaks at `best_page_break`, sets `\box255`, `\topmark`/`\firstmark`/`\botmark` (§1016), places insertions, then calls the user's `\output` routine if there is one (§1025), which normally `\shipout`s the box. Otherwise it uses the default and ships the page directly.
- The page builder keeps penalties **local to the current page**. It reconsiders only when a new breakpoint arrives. In an interactive editor, repagination is "re-run `build_page` from the first changed paragraph": the cost is proportional to the number of items from the changed point to the end of the document, unless you stop when a page boundary lands exactly where it did before.
- Floating insertions and `\vadjust` come from the line packaging stage, so a footnote feature would need Part 45's insert logic.

## 6. Math layout (Parts 34-36, §680-767; L13329-15107)

- **mlist and noads.** Math is first parsed (Part 48 §1136-1207) into an *mlist* of noads (§681-698): ordinary, op, bin, rel, open, close, punct, inner, radical, fraction, under, over, accent, vcenter, left, right. They have `nucleus`/`supscr`/`subscr` fields (`noad_size` §681, `fraction_noad_size` §683) that hold a math char, a sub-box, or a sub-mlist, and style nodes (§688) and choice nodes.
- **`mlist_to_hlist`** §726 L14279: two passes. Pass 1 (§727-755) converts each noad to a box, based on its type and style (`D`, `T`, `S`, `SS` plus cramped variants), using `make_op` §749, `make_fraction` §743, `make_radical` §737, `make_math_accent` §738 (skew computation §738), `make_scripts` §756, `make_left_right` §762, `make_ord` §752 (ligatures/kerns inside math).
- Pass 2 (§760 L14969): inserts the **inter-atom spacing** from the 8×8 table (§764) (thin/med/thick), set by the atom types and style. It also adds penalties (`\binoppenalty`, `\relpenalty`).
- **Font parameters:** math needs two special fonts per size: family 2 (`mathsy`, §700, 22 params, e.g. `axis_height`, `num1..3`, `sup1..3`) and family 3 (`mathex`, §701, 13 params). Three sizes (text, script, scriptscript, §699). Without these fonts no math layout is possible.
- `clean_box` §720 and `fetch` §722 get chars/boxes for noad fields. `char_box` §709 and `var_delimiter` handle delimiters, including the "extensible" recipes (stacked pieces, §713).
- Displays (`$$`): `after_math` §1194 L22405 and `resume_after_display` §1200. Display equations break the paragraph, so `prev_graf` is saved.
- **TX implication:** math is a self-contained module. It maps a tree to an hlist, with no hyphenation and no search. It can be added later. In a WYSIWYG editor the real design problem is editing the tree (the UI), not the layout.

## 7. Alignment (Part 37, §768-812)

`\halign`/`\valign`: unset nodes, a template of `u#v` columns, spans, `\tabskip` glue, `fin_col` §791, `fin_row` §799, `fin_align` §800. The part itself says it is the hardest in the program. Tables are the likely route for TX's table feature, but we could build tables without the template mechanism.

## 8. Parameters (eqtb, Part 17, §220-255; L4444-5478)

All of TeX's settings live in one array `eqtb`, in regions. Glue params (`line_skip`, `baseline_skip`, `par_skip`, `left_skip`, `right_skip`, `space_skip`, `par_fill_skip`, ... §224 `glue_base`), then 
registers, `par_shape_loc` §230, box registers (`box_base`), `int_base` (`\tolerance` `\hyphenpenalty` `\clubpenalty` etc., §236, `\looseness`), `dimen_base` (`\hsize` `\parindent` `\vsize` `\hoffset` etc., §247). Group scoping is by a save stack with `eq_define` §277 / `unsave` §281.

The "paragraph-level overrides global settings" idea in the plan matches TeX exactly: TeX groups hold their own values of these parameters, applied at the moment `\par` runs. The values used by `line_break` are the ones in force *at the end of the paragraph*.

### Defaults worth having in TX's first-run dialog (all in eqtb)
`\hsize`, `\parindent`, `\parskip`, `\baselineskip`, `\lineskip`, `\lineskiplimit`, `\leftskip`/`\rightskip`, `\tolerance` (200), `\pretolerance` (100), `\emergencystretch`, `\linepenalty` (10), `\hyphenpenalty` (50), `\exhyphenpenalty` (50), `\clubpenalty`, `\widowpenalty`, `\adjdemerits` (10000), `\doublehyphendemerits` (10000), `\finalhyphendemerits` (5000), `\vsize`, `\maxdepth`, `\topskip`, plus font and size. Default numeric values come from *The TeXbook* (plain.tex), not from tex.web. **tex.web only defines the names, ranges and zero initial values.**

## 9. Output: DVI and shipping (Parts 31-32, §583-643)

- DVI is a stack-based byte format (§586): `set_char`, `set_rule`, `put_*`, `right/w/x/down/y/z`, `push/pop`, `fnt_def`, `bop`/`eop`, `post`. Movement optimisation with w/x/y/z registers (`movement` §607 L12072, `prune_movements` §615).
- `hlist_out` §619 L12330 and `vlist_out` §629 L12526 walk a box tree, tracking `cur_h`, `cur_v`, and **converting glue ratios to positions** (§625 "Move right or output leaders"). Leaders (§626-628), rule drawing, whatsits.
- `ship_out` §638 L12681 checks page size and emits the page.
- **TX implication:** the walk is exactly what a drawing routine needs: the same traversal, but calling a draw function (CoreText/Quartz) per char run and per rule rather than writing DVI bytes. The glue calculation is `glue_set` times stretch.

## 10. Chief executive and building lists (Parts 46-49)

`main_control` §1030 is the big `case` over (mode, command). The relevant paragraph logic:
- `\par`/RETURN: `new_graf` §1091 starts a paragraph (adds the `\parindent` box, resets `space_factor`, sets `prev_graf`). A paragraph ends via `line_break` (§1096). Then `build_page` is called.
- `\hbox`, `\vbox` building: `package` §1086, `box_end` §1075, `begin_box` §1079.
- Inter-word spaces: §1041 "Append a normal inter-word space".
- Discretionaries: `build_discretionary` §1119 L21420.

Most of these routines are glue between the input language and the list builders. For a WYSIWYG editor, TX will construct nodes directly from edit operations (insert char at position, etc.), skipping Parts 20-29 and most of 47-49.

## 11. What TX can reuse, in the order the dependencies run

1. **Scaled arithmetic + `badness`** (§99-110).
2. **Node model** (§133-161), reduced to what TX needs. Skip the Pascal `mem` allocator, use ordinary structs or arrays.
3. **Font metrics** (§539-582): char widths, lig/kern.
4. **`hpack`** (§649).
5. **`line_break` + `try_break` + `post_line_break`** (§813-890).
6. **Hyphenation** (§891-966, pass-2 only).
7. **`vert_break`/`build_page`** (§967-1028).
8. **Math**, **alignment**, **extensions**: later.

## 12. Hooks for the plan's specific asks

- *Recompute paragraph per keystroke:* `line_break` consumes a node list. The easiest first implementation is to keep each paragraph as a node list, rebuild the char/glue/penalty nodes on edit and call `line_break` as is. Optimisations: (a) incremental restart, (b) keep the pass-1 result when the edit does not change the answer, (c) cache widths per word, (d) cache hyphenation per word.
- *Paragraph-level style overrides:* represent them as a struct of overrides over the global defaults. The `line_break` parameters listed in section 2 are all that matter per paragraph (hsize, indents, tolerance, penalties, skips, `\parshape`, looseness).
- *Letter-level parameters:* font, size and other attributes become part of the char node's `font` field (TeX makes a new font identifier per font+size). Style runs are simply different `font` numbers in the hlist; kerns/ligs are computed per font run (the lig/kern program works within one font).
- *Page overflow:* `build_page` handles it in one pass over the contributions. For a WYSIWYG view we also need to re-run after any change that alters a paragraph's height.

## 13. Things tex.web does NOT contain

Default parameter values (see plain.tex, *The TeXbook*), the hyphenation patterns (hyphen.tex), any fonts or TFM files, and the macro packages. Knuth's text is the algorithm specification. The behaviours that matter here (breaking, badness, demerits, page costs) are fully specified in it, and we can implement them in C.

## Appendix: quick find table (section → line)

| Item | § | Line |
|---|---|---|
| `badness` | 108 | 2337 |
| `get_node`/`free_node` | 125/130 | 2702/2785 |
| node types | 133-161 | 2828-3305 |
| memory layout (list heads) | 162 | 3306ff |
| `show_box` | 198 | 3875 |
| semantic nest (`mode`, `prev_graf`, `space_factor`) | 211-219 | 4220ff |
| eqtb regions / `\hsize` etc. | 222-255 | 4444-5478 |
| `read_font_info` | 560 | 10911 |
| `new_character` | 582 | 11312 |
| `hlist_out` / `vlist_out` / `ship_out` | 619/629/638 | 12330/12526/12681 |
| `hpack` / `vpackage` | 649/668 | 12912/13161 |
| `mlist_to_hlist` | 726 | 14279 |
| `make_fraction` / `make_op` / `make_scripts` | 743/749/756 | 14583/14679/14884 |
| `fin_align` | 800 | 15743 |
| `line_break` | 815 | 16054 |
| `try_break` | 829 | 16364 |
| demerits formula | 859 | 16900 |
| "Find optimal breakpoints" (3-pass loop) | 863 | 16986 |
| legal-breakpoint switch | 866 | 17066 |
| `post_line_break` | 877 | 17260 |
| `\rightskip` insertion | 881 | 17341 |
| try to hyphenate | 894 | 17512 |
| `hyphenate` | 895 | 17558 |
| `reconstitute` | 906 | 17786 |
| `new_hyph_exceptions` | 934 | 18265 |
| `new_patterns` / `init_trie` | 960/966 | 18727/18837 |
| `prune_page_top` / `vert_break` / `vsplit` | 968/970/977 | 18869/18914/19047 |
| `build_page` | 994 | 19416 |
| page cost / best break | 1005 | 19558ff |
| `fire_up` | 1012 | 19709 |
| `main_control` | 1030 | 20034 |
| char/lig/kern main loop | 1034 | 20132 |
| `app_space` | 1043 | 20359 |
| `new_graf` | 1091 | 21117 |
| `build_discretionary` | 1119 | 21420 |
| `after_math` | 1194 | 22405 |
| extensions (whatsits) | 1340ff | 24529ff |
