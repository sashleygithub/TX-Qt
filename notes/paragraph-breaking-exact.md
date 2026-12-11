# Paragraph breaking in tex.web: exact reference

Scope: Parts 38-43 (L15997-18849, §813-966), plus the node and glue structures they use (§133-161, L2828-3305) and `badness` (§108).
I read every line of L15997-18849 in this session. Section numbers (§) and line numbers (L) come from scripts over the file, so they are exact.
This file supersedes the estimated inline section numbers in `tex-web-overview.md`.

Conventions: `l`/`r` fields are the two halfwords of a memory word. `link(p)=mem[p].hh.rh`, `info(p)=mem[p].hh.lh` (L2589-2590), `llink(p)=info(p+1)`, `rlink(p)=link(p+1)` (L2688-2689). `type`/`subtype` are the two bytes of the `info` half of word 0. All dimensions are `scaled` (sp, 65536 sp = 1 pt).

---

## 1. Section map (what is where)

| § | Line | Content |
|---|---|---|
| 813 | 15997 | Intro. Plass-Knuth algorithm. |
| 814 | 16024 | `line_break` contract. Global `just_box`. |
| 815 | 16054 | `procedure line_break(final_widow_penalty)`. |
| 816 | 16077 | Get ready: move hlist to `temp_head`, append `\parfillskip`, init `init_cur_lang`/`l_hyf`/`r_hyf`, `pop_nest`. |
| 817 | 16099 | Fitness constants (`very_loose_fit=0, loose_fit=1, decent_fit=2, tight_fit=3`). |
| 819 | 16123 | Active node format. |
| 820 | 16158 | `last_active` init. |
| 821 | 16162 | Passive node format. |
| 822 | 16193 | Delta node format. |
| 823 | 16211 | `active_width`, `cur_active_width`, `background`, `break_width`. `do_all_six`. |
| 824 | 16234 | The alpha/beta/gamma explanation. |
| 825-827 | 16273 | `check_shrinkage`, `finite_shrink`, `background` initialised from `\leftskip`+`\rightskip`. |
| 828 | 16316 | `cur_p`, `second_pass`, `final_pass`, `threshold`. |
| 829 | 16364 | `procedure try_break(pi, break_type)`. |
| 830 | 16389 | `try_break` locals. |
| 831 | 16406 | Clamp `pi` (`>=inf_penalty` → return if positive, else `eject_penalty`). |
| 832 | 16416 | Pass over delta nodes in `try_break`. |
| 833-834 | 16423 | `awful_bad`, `minimal_demerits[]`, `best_place[]`, `best_pl_line[]`, `minimum_demerits`. |
| 835 | 16461 | "If a line number class has ended": create active nodes, compute line width. |
| 836 | 16474 | Create new active nodes for the best feasible breaks. |
| 837-842 | 16496-16608 | `break_width` computation, including discretionary handling. |
| 843-844 | 16619-16644 | Insert delta nodes around a new active node. |
| 845 | 16646 | Insert new active + passive node. |
| 847 | 16676 | `\parshape`/hanging indent data (`easy_line`, `last_special_line`, `first_width`, ...). |
| 848-850 | 16702-16748 | Line lengths. |
| 851 | 16750 | Consider demerits for line `r` to `cur_p`. |
| 852 | 16781 | Badness when stretching, and fitness class. |
| 853 | 16806 | Badness when shrinking. |
| 854 | 16815 | Prepare to deactivate; final-pass artificial demerits. |
| 855 | 16833 | Record a new feasible break (updates `minimal_demerits`). |
| 859 | 16900 | **The demerits formula.** |
| 860 | 16912 | Deactivate node `r` (and fix up deltas). |
| 861 | 16940 | Update active widths when first active node is deleted. |
| 862 | 16956 | Part 39 intro. `auto_breaking`, `prev_p`. |
| 863 | 16986 | **Find optimal breakpoints** (the 3-pass loop). |
| 864 | 17025 | Initial active node. |
| 865 | 17039 | Clean up break nodes. |
| 866 | 17054 | Main switch: where `try_break` is called. |
| 867 | 17094 | Inner loop over character nodes. |
| 868 | 17109 | Legal-breakpoint test for glue. |
| 869-871 | 17125-17176 | Discretionary processing in the scan (`disc_width`). |
| 872-875 | 17178-17238 | Final break, best active node, looseness. |
| 876 | 17240 | Hands off to `post_line_break`. |
| 877 | 17260 | `procedure post_line_break`. |
| 878 | 17286 | Reverse passive chain (`prev_break` → `next_break`). |
| 879 | 17297 | Prune discardables at the start of the next line. |
| 880 | 17321 | Justify one line. |
| 881-886 | 17338-17400 | Fix the end of line; disc → compulsory; `\rightskip`. |
| 887 | 17402 | `\leftskip`. |
| 888 | 17413 | Append box to vlist. |
| 889 | 17420 | `hpack(q, cur_width, exactly)`; `shift_amount := cur_indent`. |
| 890 | 17438 | Inter-line penalty. |
| 891-899 | 17457-17648 | Part 40: pre-hyphenation. |
| 894 | 17540 | "Try to hyphenate the following word". |
| 895 | 17556 | `procedure hyphenate`. |
| 896 | 17567 | Skip to `ha`. |
| 897 | 17594 | Skip to `hb`, fill `hu`/`hc`. |
| 898 | 17617 | Ligature nodes → `hu`/`hc`. |
| 899 | 17636 | Check the nodes following the word. |
| 900-905 | 17650-17780 | Part 41: post-hyphenation, replacing `ha..hb`. |
| 903 | 17681 | Replace nodes `ha..hb`. |
| 906 | 17786 | `function reconstitute(j, n, bchar, hchar)`. |
| 907-911 | 17806-17948 | Ligature/kern cursor machinery. |
| 912-918 | 17950-18070 | Building the discretionaries. |
| 919-924 | 18072-18168 | Part 42: Liang patterns (retrieval). |
| 925-933 | 18170-18252 | Exception dictionary (ordered hash). |
| 934-941 | 18254-18355 | `new_hyph_exceptions`. |
| 942-966 | 18360-18848 | Part 43: building the pattern trie (INITEX only). |

---

## 2. Data structures

### 2.1 Basic words and addresses (§113-124)

- `mem` is an array of memory words. A word has either an integer/`scaled` view `.sc`, a real `.gr`, or a pair of halfwords (`lh`, `rh`) where `lh` may itself be split into `b0`, `b1`.
- `link=rh`, `info=lh`, `type=b0`, `subtype=b1`. `null=min_halfword=0`.
- A **char node** is one word with no `type`: `font=b0`, `character=b1`, `link=rh`. `is_char_node(p) = p >= hi_mem_min`. Chars live in the high end of `mem`; all other nodes live in the low end. (§134, L2843-2883)
- `hold_head`, `temp_head`, `active`, etc. are fixed addresses near `mem_top` (§162, L3306-3345). `active = mem_top-7` and "needs two words" (L3331). `last_active = active`.

### 2.2 Node types used in a paragraph hlist (§133-161)

| Node | type | Size (words) | Fields | Line |
|---|---|---|---|---|
| char node | none | 1 | `font`, `character`, `link` | 2843 |
| hlist_node | 0 | 7 (`box_node_size`) | `width`(+1), `depth`(+2), `height`(+3), `shift_amount`(+4), `list_ptr`=`link(+5)`, `glue_order`=`subtype(+5)`, `glue_sign`=`type(+5)`, `glue_set`(+6, real) | 2885 |
| vlist_node | 1 | 7 | same | 2937 |
| rule_node | 2 | 4 | `width`, `depth`, `height`; −2^30 = running | 2942 |
| ins_node | 3 | 5 | float_cost, ins_ptr | 2966 |
| mark_node | 4 | 2 | `mark_ptr` | 2984 |
| adjust_node | 5 | 2 | `adjust_ptr` | 2994 |
| ligature_node | 6 | 2 | `lig_char(p)=p+1` (font/char), `lig_ptr` = list of original chars; `subtype`: bit 0 = right boundary, bit 1 = left boundary | 3003 |
| disc_node | 7 | 2 | `pre_break=llink`, `post_break=rlink`, `replace_count=subtype` | 3040 |
| whatsit_node | 8 | ≥2 | | 3069 |
| math_node | 9 | 2 | `width`; `subtype`: `before=0`/`after=1` | 3087 |
| glue_node | 10 | 2 | `glue_ptr=llink`, `leader_ptr=rlink`; `subtype` = parameter number+1 (`right_skip_code+1` etc.), 98 `cond_math_glue`, 99 `mu_glue`, 100-102 leaders | 3112 |
| kern_node | 11 | 2 | `width`; `subtype`: 0 normal (font kern), 1 `explicit`, 2 `acc_kern` | 3225-3238 |
| penalty_node | 12 | 2 | `penalty=mem[p+1].int`; ≥10000 = never, ≤−10000 = forced | 3250-3260 |
| unset_node | 13 | 7 | alignment only | 3272 |

Rules the algorithm relies on:
- `precedes_break(p) = type(p) < math_node` and `non_discardable(p) = type(p) < math_node` (L3109-3110). These make glue breakable only after a non-math node, and make everything of type ≥ 9 (math, glue, kern, penalty) disposable at a line start.
- Glue and penalty nodes occupy the same space (`small_node_size`=2) — `line_break` §816 reuses a trailing glue node as a penalty (L16073-16083).

### 2.3 Glue specification (§150, L3147-3172)

A glue node holds `glue_ptr` to a shared spec. Spec layout (4 words, `glue_spec_size`):
- word 0: `glue_ref_count = link` (reference count minus one), `stretch_order = type`, `shrink_order = subtype`
- word 1: `width` (`mem[p+1].sc`)
- word 2: `stretch` (`mem[p+2].sc`)
- word 3: `shrink` (`mem[p+3].sc`)
- Orders: `normal=0, fil=1, fill=2, filll=3`.
- `new_spec` copies a spec (§151), `new_param_glue(n)` makes a glue node from parameter `n` with `subtype = n+1` and bumps the shared spec's ref count (§152, L3191), `new_glue`, `new_skip_param` (§153-154).
- **For TX:** specs are shared and ref-counted so that thousands of inter-word glues in a paragraph cost one spec. This is a size optimisation, not a semantic one. A C implementation could use a pointer to an immutable spec.

### 2.4 `badness` (§108, L2337)

```
badness(t,s):
  t = 0              -> 0
  s <= 0             -> inf_bad (10000)
  r = (t<=7230584) ? (t*297) div s
      : (s>=1663497) ? t div (s div 297) : t
  r > 1290           -> inf_bad
  else               -> (r*r*r + 0x20000) div 0x40000       (r^3/2^18 rounded)
```
Octal constants in source: `@'400000`=131072, `@'1000000`=262144. Result is monotone: `badness(t+1,s) >= badness(t,s) >= badness(t,s+1)`.
Constants in the line breaker: `inf_bad=10000`, `awful_bad = @'7777777777 = 2^30−1 = 1073741823` (L16435), `deplorable=100000` (page builder only).

### 2.5 Active, passive and delta nodes (§819-823, L16123-16232)

All three are in the same `mem`, reached via `link`.

**Active node** (3 words, `active_node_size=3`):
- word 0: `link` = next node in the active list; `type` = `unhyphenated(0)` or `hyphenated(1)` (set from `break_type`); `subtype` = `fitness`.
- word 1: `break_node = rlink` (pointer to this break's passive node); `line_number = llink` (number of the line that **starts after** this break).
- word 2: `total_demerits` (`mem[p+2].int`).
- Head `active` (= `last_active`): `type=hyphenated`, `line_number=max_halfword (65535)`, `subtype=0` (§820). It serves as a sentinel so loops end when `r = last_active` and `line_number(last_active) > old_l`.
- The active list is ordered by `line_number`, except lines `> easy_line` are an equivalence class and may be in any order relative to one another (§819, L16144-16147).

**Passive node** (2 words, `passive_node_size=2`):
- word 0: `link` = the passive node created just before (a stack of all passive nodes created this pass, through global `passive`); `serial = info` (only for tracing).
- word 1: `cur_break = rlink` (the node in the hlist at which this break occurs); `prev_break = llink` (the passive node for the previous break on the best path to here).
- These nodes form a **tree** (every node points to its best predecessor). After the final selection they form a chain from the last break back to the beginning. `post_line_break` reverses that chain (§878).

**Delta node** (7 words, `delta_node_size=7`, `type=delta_node=2`):
- words 1-6 = six scaled numbers: natural width, stretch at order 0, 1 (fil), 2 (fill), 3 (filll), shrink.
- A delta between active nodes `p` and `r` (`link(p)=q`, `link(q)=r`) holds α(p)−α(r) — the "start-of-line" prefix difference between the two lines. This is what lets `try_break` update `cur_active_width` by adding deltas as it walks the list, instead of storing absolute prefix sums.

### 2.6 Globals of the algorithm (§823-834, §847, L16227-16445)

```
active_width[1..6]      line material from the first active node to cur_p
cur_active_width[1..6]  same, but relative to the active node r being examined
background[1..6]        width of an empty line: \leftskip + \rightskip (§827, L16307-16314)
break_width[1..6]       length "from cur_p to cur_p": background minus the material after
                        cur_p discarded at a break (§837)
```
Index 1 = natural width; 2 = stretch order 0; 3,4,5 = fil, fill, filll; 6 = shrink. (There is only one shrink register because infinite shrink is rejected: §825-826 `finite_shrink`.)
```
minimal_demerits[0..3], best_place[0..3], best_pl_line[0..3], minimum_demerits   (§833)
easy_line, last_special_line, first_width, second_width, first_indent, second_indent  (§847)
cur_p, second_pass, final_pass, threshold                (§828)
best_bet, fewest_demerits, best_line, actual_looseness, line_diff   (§872)
disc_width                                               (§839)
```

### 2.7 Line-length model (§847-850, L16676-16748)

- `par_shape_ptr = null` and `hang_indent = 0`: `last_special_line=0`, `second_width=hsize`, `second_indent=0`.
- Hanging indentation: `last_special_line = |hang_after|`. If `hang_after < 0`: the first `|hang_after|` lines have width `hsize−|hang_indent|` and indent `max(hang_indent,0)`; otherwise the lines after the first `hang_after` do.
- With `\parshape`: record of `n` pairs (indent, width) at `par_shape_ptr+2k-1`, `+2k`; lines `>n` use the last pair.
- `easy_line = last_special_line` if `looseness=0`, else `max_halfword`.
- §850 "Compute the new line width": if `l > easy_line` then `line_width = second_width` and `old_l = max_halfword−1`; else `old_l = l` and the width depends on `l`.
- Meaning of `easy_line`: line numbers above it all have the same length, so **their identity does not matter** when `looseness=0`; that merges them into one equivalence class in the DP, and the number of active nodes stays bounded.

---

## 3. `line_break` (§815-816, §862-875)

### 3.1 Setup (§816, L16077-16105; §827 L16307; §834 L16447; §848 L16705)

1. `link(temp_head) := link(head)`. If the list's last node is a char or non-glue, append `penalty(inf_penalty)`. If it is a glue, turn it into `penalty(inf_penalty)` and free the glue ref. Then `link(tail) := new_param_glue(par_fill_skip_code)`.
2. `init_cur_lang`, `init_l_hyf`, `init_r_hyf` are unpacked from `prev_graf` (`mod 2^16`, `div 2^22`, ...).
3. `pop_nest` (leave horizontal mode).
4. `check_shrinkage` on `\leftskip`, `\rightskip`; `background[1]=width(l)+width(r)`; `background[2..5]` = the stretch at its order; `background[6]=shrink(l)+shrink(r)`.
5. `minimum_demerits = minimal_demerits[0..3] = awful_bad`.
6. Line-length model (§848).

### 3.2 Passes (§863, L16986-17023)

```
threshold = pretolerance
if threshold >= 0:  second_pass = final_pass = false
else:               threshold = tolerance; second_pass = true; final_pass = (emergency_stretch <= 0)
loop:
   threshold = min(threshold, inf_bad)
   if second_pass: init hyphenation  (§891: init_trie if needed; cur_lang, l_hyf, r_hyf)
   create the first active node (§864)
   cur_p = link(temp_head); auto_breaking = true; prev_p = cur_p
   while cur_p != null and link(active) != last_active: <§866>  advance cur_p
   if cur_p == null:  <§873: try_break(eject_penalty, hyphenated); pick best active node
                      if looseness==0 goto done; else §875; if (actual_looseness==looseness or final_pass) goto done>
   free all active/delta/passive nodes (§865)
   if not second_pass:   threshold = tolerance; second_pass = true; final_pass = (emergency_stretch <= 0)
   else:                 background[2] += emergency_stretch; final_pass = true
done:
```
- The loop condition `link(active) != last_active` means: the pass ends **early** if the active list becomes empty (no node can reach the current position within `threshold`). The pass is then a failure, and the next pass begins.
- §864 (L17030): the first active node: `type=unhyphenated`, `fitness=decent_fit`, `break_node=null`, `line_number = prev_graf+1`, `total_demerits=0`, `link(active)=q`, `active_width := background`, `passive = null`.
- Note the order: `try_break` is called at each legal break, then `cur_p` advances. At the end of the list `try_break(eject_penalty, hyphenated)` is the final forced break.

### 3.3 Legal breakpoints and the width accumulation (§866-871, L17054-17176)

`act_width == active_width[1]`. `kern_break` (macro): if the next node is not a char and `auto_breaking` and is glue, `try_break(0, unhyphenated)`; then `act_width += width(cur_p)`.

For each node `cur_p`:
- **char nodes** (§867): add widths of the whole run; `prev_p` = first char of the run.
- `hlist_node`, `vlist_node`, `rule_node`: `act_width += width`.
- `whatsit_node`: see §1362 (L24793), it only changes `cur_lang`, `l_hyf`, `r_hyf` in the paragraph.
- **glue_node** (§868): if `auto_breaking` and (`prev_p` is a char node, or `type(prev_p) < math_node`, or `prev_p` is a non-explicit kern) then `try_break(0, unhyphenated)`. Then `check_shrinkage(glue_ptr)`, `act_width += width(q)`; `active_width[2+stretch_order(q)] += stretch(q)`; `active_width[6] += shrink(q)`. Then, if `second_pass and auto_breaking`, try to hyphenate the following word (§894).
- **kern_node**: explicit kern → `kern_break`; otherwise just add the width.
- **ligature_node**: width of `lig_char`.
- **disc_node** (§869-871, L17128-17176): `s = pre_break`. If null, `try_break(ex_hyphen_penalty, hyphenated)`. Otherwise sum its widths into `disc_width`, add `disc_width` to `act_width`, `try_break(hyphen_penalty, hyphenated)`, subtract it again. Then add the widths of the `replace_count` following nodes to `act_width` and skip them (`goto done5` so that `prev_p, cur_p` are set past the replaced nodes).
- **math_node**: `auto_breaking = (subtype = after)`; `kern_break` logic (the math node itself is a breakpoint if followed by glue).
- **penalty_node**: `try_break(penalty(cur_p), unhyphenated)`.
- `mark_node`, `ins_node`, `adjust_node`: nothing.
- Then `prev_p := cur_p; cur_p := link(cur_p)`.

**Breakpoints are therefore**: glue (preceded by a non-discardable), penalties, discretionaries, explicit-kerns followed by glue, math nodes followed by glue, and the end of the paragraph.

### 3.4 `try_break(pi, break_type)` (§829-861, L16364-16954)

Inputs: `pi` (penalty), `break_type` (`hyphenated` for disc/end of paragraph, else `unhyphenated`).

Step by step:
1. §831: if `|pi| >= inf_penalty`: `pi > 0` → return (no break); else `pi = eject_penalty`.
2. `no_break_yet = true; prev_r = active; old_l = 0; cur_active_width := active_width`.
3. Loop `r := link(prev_r)`:
   - §832: if `r` is a delta node, `cur_active_width += delta`; `prev_prev_r = prev_r; prev_r = r; continue`.
   - §835: `l = line_number(r)`. If `l > old_l` (a new line-number class begins, or we hit `last_active`):
     - If `minimum_demerits < awful_bad` and (`old_l != easy_line` or `r = last_active`): **create new active nodes** (§836).
     - If `r = last_active`: return.
     - Compute the new line width and `old_l` (§850).
   - §851: consider the line from `r` to `cur_p`:
     - `artificial_demerits = false`; `shortfall = line_width − cur_active_width[1]`.
     - Stretching (`shortfall > 0`, §852): if any of `cur_active_width[3..5]` is nonzero (infinite stretch), `b=0, fit_class=decent_fit`. Else if `shortfall > 7230584` and `cur_active_width[2] < 1663497` then `b = inf_bad, very_loose_fit` (fast path). Else `b = badness(shortfall, cur_active_width[2])`; `b>99` → `very_loose_fit`; `b>12` → `loose_fit`; else `decent_fit`.
     - Shrinking (§853): if `−shortfall > cur_active_width[6]` then `b = inf_bad+1`, else `b = badness(−shortfall, cur_active_width[6])`; `fit_class = tight_fit` if `b>12` else `decent_fit`.
     - If `b > inf_bad` or `pi = eject_penalty` (§854): if `final_pass and minimum_demerits = awful_bad and link(r) = last_active and prev_r = active` (this is the only active node left and nothing feasible has been found yet), then `artificial_demerits = true` (force this break with demerits 0, accept an overfull line). Else if `b > threshold` goto `deactivate`. `node_r_stays_active = false`.
     - Else (`b <= inf_bad` and not forced): `prev_r = r`; if `b > threshold` goto `continue` (line is too bad to be feasible but `r` stays active); `node_r_stays_active = true`.
     - **Record a new feasible break** (§855): `d = demerits (§859)`, or 0 if artificial; `d += total_demerits(r)`. If `d <= minimal_demerits[fit_class]` (**note `<=`: ties go to the later active node in the list**): `minimal_demerits[fit_class] = d; best_place[fit_class] = break_node(r); best_pl_line[fit_class] = l; minimum_demerits = min(minimum_demerits, d)`.
     - If `node_r_stays_active`, continue. Otherwise **deactivate `r`** (§860).
4. Exit via `return` in step 3.

**Create new active nodes** (§836, L16480-16494):
- If `no_break_yet`: compute `break_width` (§837).
- Insert a delta node before the new nodes (§843).
- `minimum_demerits += |adj_demerits|` (capped), giving the cutoff: **only classes with `minimal_demerits[c] <= minimum_demerits + |adj_demerits|` get a node**. The reason is stated in the source (L16474-16478): a class worse than that can never win, since moving from the best class to it costs at most `adj_demerits`.
- For each `fit_class` in 0..3 that qualifies, §845: create a passive node (`cur_break = cur_p`, `prev_break = best_place[fit_class]`) and an active node (`break_node = passive`, `line_number = best_pl_line[fit_class]+1`, `fitness = fit_class`, `type = break_type`, `total_demerits = minimal_demerits[fit_class]`), linked before `r`. Reset `minimal_demerits[fit_class] = awful_bad`.
- Reset `minimum_demerits = awful_bad`; insert the delta node for the next active node (§844).

**`break_width`** (§837-842, L16496-16608): the length "from `cur_p` to `cur_p`":
- Start with `background`. If `break_type = hyphenated` and `cur_p != null` (a discretionary), account for the replace text: subtract each replaced node's width (§841), add the post-break text (§842), add `disc_width` (the pre-break material). If `post_break = null`, the scan also continues after the replace text.
- Then walk forward from `s` and **subtract everything discarded at the start of the next line**: glue (width, stretch, shrink by order, §838), penalty (nothing), math (its width), non-explicit kern stops the walk (a font kern is kept), explicit kern is subtracted; any char or other node stops the walk.
- This is why a break's data depends on the nodes **after** the breakpoint as well as before it.

**Delta nodes around a new active node** (§843-844, L16619-16644):
- §843 before the new nodes: if `prev_r` is a delta, convert it in place (`mem[prev_r+k] += break_width[k] − cur_active_width[k]`); if `prev_r = active`, simply set `active_width := break_width`; otherwise create a delta `break_width − cur_active_width` between `prev_r` and `r`.
- §844 after the new nodes: if `r != last_active`, create a delta `cur_active_width − break_width` before `r`.

**Deactivation** (§860-861, L16912-16954): remove `r`; merge or remove adjacent delta nodes, and if the removed node was the first active node, fold the following delta into `active_width` and `cur_active_width` (§861).

**Demerits** (§859, L16900-16910), exact:
```
d = line_penalty + b
d = (|d| >= 10000) ? 100000000 : d*d
if pi != 0:
    if pi > 0:              d += pi*pi
    else if pi > eject_penalty:   d -= pi*pi
if break_type == hyphenated and type(r) == hyphenated:
    d += (cur_p != null) ? double_hyphen_demerits : final_hyphen_demerits
if |fit_class - fitness(r)| > 1:   d += adj_demerits
```
`b` here is the badness before the penalty is added; this is the quantity compared with `threshold`.
So `pi` never affects feasibility; only `b > threshold` does (except a forced break).

### 3.5 End of paragraph and looseness (§873-875, L17197-17238)

- `try_break(eject_penalty, hyphenated)` at `cur_p = null`. If the active list is nonempty:
  - §874: `best_bet` = active node with the fewest `total_demerits` (the first one in list order among ties, since it uses `<`), `best_line = line_number(best_bet)`.
  - `looseness = 0` → done.
  - §875: otherwise choose the node whose `line_number − best_line` best approaches `looseness` (shorter or longer paragraph), then lowest demerits among equals. If `actual_looseness = looseness` or `final_pass`, done; else try the next pass.
- With `looseness = 0` the first complete solution found in a pass ends the search; with `looseness != 0` a pass that does not hit the requested length falls through to the next pass unless it is the final pass.

---

## 4. `post_line_break` (§877-890, L17260-17455)

For the chosen chain:
1. §878: reverse `prev_break` to `next_break` (same field) so the list runs forward; `cur_p` = the first passive node.
2. `cur_line = prev_graf + 1`; loop over breakpoints:
   - §881 (end of line): `q = cur_break(cur_p)`.
     - glue: reuse the node as `\rightskip` (replace its spec), `goto done`.
     - disc: **make it compulsory** (§882-885): free the `replace_count` nodes after `q`; move `post_break` text to the start of the next line (before `r`), `pre_break` text after `q`; `disc_break = true` (and `post_disc_break` if the post text is non-empty).
     - math/kern: `width(q) = 0`.
     - null: `q` = last node.
     - then (except glue) insert a `\rightskip` glue after `q` (§886).
   - §887: detach the line (`link(q) := null`); `link(temp_head)` = remainder; prepend `\leftskip` glue unless it is `zero_glue`.
   - §889: `cur_width`, `cur_indent` from `\parshape`/hanging data; `adjust_tail := adjust_head; just_box := hpack(q, cur_width, exactly); shift_amount(just_box) := cur_indent`.
   - §888: `append_to_vlist(just_box)` (computes `\baselineskip`/`\lineskip` interline glue); then any `\vadjust`/`\insert`/`\mark` material taken out by `hpack` is appended.
   - §890: if this is not the last line: `pen = inter_line_penalty`; first line `+= club_penalty`; the line before last `+= final_widow_penalty`; a disc break `+= broken_penalty`; append `penalty(pen)` if nonzero.
   - Increment `cur_line`; `cur_p := next_break(cur_p)`; if there is another line and the last one didn't end on a disc with a post-break, **prune** (§879): drop glue, penalty, math and non-explicit-kern nodes (everything with `type >= math_node`, except a kern that isn't explicit, stops) from the start of the next line, except where the node is itself the next break.
3. Final check `cur_line = best_line` and the remainder is empty, else `confusion("line breaking")`. `prev_graf := best_line − 1`.

The pruning (§879) matches exactly the look-ahead in §837 that was subtracted from `break_width`, so the widths used in the DP are the widths of the lines that get packed.

---

## 5. Pre-hyphenation, Part 40 (§891-899, L17457-17648)

Called from the line loop (§866 glue case) only if `second_pass and auto_breaking`.

§894 (L17543-17554): from glue node `cur_p`, `prev_s = cur_p; s = link(prev_s)`.
1. **Skip to `ha`** (§896, L17570-17592): loop over `s`:
   - char node: `c = character(s)`, `hf = font(s)`.
   - ligature node: if `lig_ptr = null` skip it; else use the first original char.
   - normal (font) kern: skip. whatsit: process it (language change) and skip.
   - anything else: give up (`done1`).
   - if `lc_code(c) != 0` this is the first letter: if `lc_code(c) = c` (lower case) or `uc_hyph > 0` accept (`done2`), otherwise give up. Non-letters (`lc_code = 0`) are skipped (this is how leading punctuation is passed over).
   - `hyf_char = hyphen_char[hf]`; if outside 0..255, give up. `ha = prev_s` (the node before the first letter).
2. `l_hyf + r_hyf > 63` → give up.
3. **Skip to `hb`** (§897-898, L17594-17634): collect letters into `hu[1..hn]` (original) and `hc[1..hn]` (`lc_code` of each); stop at a char of another font, a non-letter, `hn = 63`, any node other than char/ligature/normal kern. Ligature nodes are expanded into their original chars (all must be letters, else stop: `goto done3`). Record `hb`, and the `hyf_bchar` (right boundary char).
4. §899 (L17636-17648): need `hn >= l_hyf + r_hyf`. Then check what follows `hb`: skip ligatures and normal kerns; accept if the next is an explicit kern, whatsit, glue, penalty, ins, adjust, or mark (`done4`); anything else (e.g. a box, math, disc) cancels.
5. `hyphenate`.

Conclusion: a candidate word is a maximal run of letters of **one font**, entered by passing glue, and ended by glue/penalty/explicit kern/etc. (so: not before boxes, math, or user discretionaries).

---

## 6. `hyphenate` (§895-918, L17556-18070)

```
hyphenate:
    <Find hyphen locations for hc[1..hn], or return>                 (§923)
    <If no odd hyf[j] for l_hyf <= j <= hn-r_hyf: return>             (§902)
    <Replace nodes ha..hb by the reconstituted word with discretionaries>   (§903)
```

### 6.1 Finding hyphen positions (§923-933, L18145-18252)

- `hyf[0..hn] = 0`.
- **Exceptions first** (§930-932): hash `h` from `hc[1..hn]` + language: `h = hc[1]; for j in 2..hn+1: h = (h+h+hc[j]) mod 307` (`hyph_size = 307`, §12 L451; the language code is appended as char `hc[hn+1]`). Search downward from `h` in the ordered hash table (words sorted by (length, then lexicographic)): stop with "not found" at an empty slot or a word that compares less. If equal, set `hyf[k]=1` for each stored position (§932) and skip the patterns.
- **Patterns** (§923): require patterns for `cur_lang` (`trie_char(cur_lang+1) == cur_lang`). `hc[0]=0; hc[hn+1]=0; hc[hn+2]=256`. For `j` from 0 to `hn−r_hyf+1`: walk the trie from `z = trie_link(cur_lang+1)+hc[j]` matching `hc[l]`: `while hc[l] = trie_char(z)`; at each node with `trie_op(z) != 0` apply its op chain (§924): `v = trie_op(z); repeat v += op_start[cur_lang]; i = l − hyf_distance[v]; hyf[i] = max(hyf[i], hyf_num[v]); v = hyf_next[v] until v = 0`. Then `l++; z = trie_link(z)+hc[l]`.
- Finally `hyf[0..l_hyf−1] = 0` and `hyf[hn−r_hyf+1..hn] = 0` (§923 end, L18159-18160).
- A hyphen is permitted after `hc[j]` iff `hyf[j]` is **odd**.
- Work done: O(hn²) trie steps worst case, usually small (the match breaks at the first failed char).

### 6.2 Replacement (§903, L17692-17718)

Goal: replace nodes `ha+1 .. hb` by a reconstituted word with a `disc_node` at each hyphen.
- Save `q = link(hb)`; cut the list after `ha` (`r = link(ha)`), flush `r` later.
- Decide how to treat the node `ha` (the node before the first letter): if it is a char of the same font, keep its character in `hu[0]` and an `init_list` (the punctuation that may form ligatures with the first letter); if it is a ligature of the same font, take its original chars as `init_list` (with `init_lig = true`, `init_lft` = left-boundary flag); else `hu[0] = 256` (the left boundary char) or skip it (`j := 1`).
- `s` = node before the reconstituted word; `j = 0 or 1`.

### 6.3 `reconstitute(j, n, bchar, hchar)` (§906-911, L17747-17948)

- Purpose: translate `hu[j..n]` into char/ligature/kern nodes using the font's lig/kern program, as the main loop would, **optionally pretending that `hchar` (the hyphen) follows**.
- Returns `m`, the index of the last original char "consumed" by the nodes it produced (`link(hold_head)` list); `hyphen_passed` = the first `k` in `j..m` where `hyf[k]` is odd **and** the result would differ if `hchar` followed `x_{k+1}` (0 if none).
- Machinery: a "cursor" between `cur_l` and `cur_r`, a ligature stack `lig_stack`, and flags `ligature_present`, `lft_hit`, `rt_hit`. Lig/kern ops (`op_byte`): 0 `=:`, 1,5 `=:|`, 2,6 `|=:`, 3 `|=:|`, 7,11 `|=:|>`... (§911, L17916-17948), `kern_flag` for kerns.
- It runs the lig/kern program twice when needed: once with the hyphen (`cur_rh = hchar`) and once with the real next character.
- §908 sets up (`j = 0` uses `init_list`), §909 the program loop, §910 appends the ligature and/or kern to the translation (`wrap_lig`, `pop_lig_stack`).

### 6.4 Building discretionaries (§913-918, L17969-18070)

```
repeat
    l = j;  j = reconstitute(j, hn, bchar, hyf_char) + 1
    if hyphen_passed = 0:
         link(s) = link(hold_head); advance s to end
         if odd(hyf[j-1]): l = j; hyphen_passed = j-1; link(hold_head) = null
    if hyphen_passed > 0:                                (§914)
         repeat
            r = new disc node; link(r) = link(hold_head); major_tail = r; count r_count nodes
            i = hyphen_passed; hyf[i] = 0
            pre_break(r)  = reconstitute of hu[l..i] followed by hyf_char   (§915)
            post_break(r) = reconstitute of hu[i+1..]  until in sync with the main branch (§916-917)
            replace_count(r) = r_count (forget the disc if r_count > 127)    (§918)
            hyphen_passed = j-1; link(hold_head) = null
         until not odd(hyf[j-1])
until j > hn
link(s) = q
```
- The three lists of a `disc_node`: `pre_break` (text before the break when taken), `post_break` (text after), and the following `replace_count` nodes (the text if **not** taken).
- A hyphen at a position that changes ligatures yields different pre/post/replace lists; a *new* hyphen immediately after another is allowed if both branches end at `j−1` (L17985-17991).
- Result is an hlist with disc nodes only where hyphenation was found. Pass 2 and the emergency pass keep these nodes, because the hlist is modified in place (nothing re-hyphenates a word twice in the same paragraph unless the passes restart; see §8 below).

---

## 7. Pattern storage, Parts 42-43 (§919-966)

Retrieval (§921, L18125-18134): `trie` is an array of `two_halves` with `trie_link = rh`, `trie_char = b1`, `trie_op = b0`. Per language, the root is `trie_link(cur_lang+1)`; `hyf_distance[]`, `hyf_num[]`, `hyf_next[]` are indexed by op number plus `op_start[lang]`.

Construction (INITEX only):
1. §960-965 `new_patterns`: parse `\patterns{...}`: letters (`.` = word boundary = 0) interleaved with digits. Digits go into `hyf[k]`; letters into `hc[k]`. For each pattern: compute the op chain from the last position backwards (`v = new_trie_op(k−l, hyf[l], v)` for each nonzero `hyf[l]`, §965) and insert `hc[0]=cur_lang, hc[1..k]` into a **linked trie** (`trie_c, trie_o, trie_l(first child), trie_r(next sibling)`; children sorted by char; §963-964). "Duplicate pattern" is an error.
2. §944 `new_trie_op(d, n, v)`: hash a triple (distance, value, next) (+ language) to a small op number, ≤ `max_quarterword−min_quarterword` per language; §945 sorts the ops by language.
3. §966 `init_trie`: `compress_trie` merges identical subtries (`trie_node` hash on (c, o, l, r), §948-949), then `first_fit`/`trie_pack` (§953-957) pack each sibling family into the sparse `trie` array at the first offset where all family members fit; unused slots form a doubly-linked hole list; finally `trie_fix` (§959) writes `trie_link/char/op`, and holes are zeroed (§958). `trie_char(0)='?'`, and the root of the first language is forced to location 1.
4. After `init_trie`, `trie_not_ready = false`; `\patterns` then errors "Too late".

For TX: loading patterns is a one-time job. A simpler packed-trie or even hash-of-substrings implementation is fine, but TeX's data is **language patterns text files** (e.g. `hyphen.tex`: `\patterns{ .ach4 ...}`). TX can parse those directly.

Exceptions (§934-941): `new_hyph_exceptions` reads words with `-` marking breaks, stores `hc` as a string with the language appended, `hyph_list` = list of positions; ordered hash with swap-on-insert (§940-941).

---

## 8. Making it incremental (design analysis, no code)

### 8.1 What the state at a breakpoint depends on

Fix the paragraph parameters (`hsize`/`\parshape`/hang, `\leftskip`/`\rightskip`, `threshold`, `looseness`, penalties, fonts). Then the contents of the data structure **after processing `try_break` at breakpoint `b`** (the active list with `line_number`, `fitness`, `type`, `total_demerits`, and `break_node`; the passive tree; and the width registers) are a pure function of:
- the nodes from the start of the paragraph up to `b` and the few discardable nodes immediately after `b` (the look-ahead of §837), and
- the pass number (`threshold`; whether hyphenation is on; `emergency_stretch`).

Nothing in `try_break` looks at nodes beyond that look-ahead, and it never looks at the future of the paragraph. So the algorithm is a **left-to-right dynamic programme** whose "prefix state" can be saved and restored.

### 8.2 Why a straightforward snapshot does not work with the stock structures

`try_break` mutates the active list in place: it deletes active nodes (§860), merges deltas, and `active_width` changes. A snapshot of the active list at every breakpoint would require copying the list each time. The delta representation also makes a node's absolute position implicit (only relative to its neighbours).

### 8.3 A restructured formulation that makes it cheap

Represent each feasible break as an **immutable record**:
```
Break { pos (node), type, fitness, line_number, total_demerits, prev (Break*), 
        alpha[6] }   // absolute prefix sums at the point just after the break
```
- Use 64-bit absolute prefix sums instead of deltas (TeX uses deltas to avoid 32-bit overflow, §824, L16257: a long paragraph easily exceeds 2^31 sp = 32768 pt in total width). Then `cur_active_width = γ + β(cur_p) − α(r)` is computed directly from the record `r`, and the delta machinery (§832, §843-844, §860-861) disappears.
- The active list at breakpoint `b` is "the records still alive". Add to each record a `died_at` index (the breakpoint at which `try_break` removed it, or ∞). The set alive at `b` = records created at breakpoints `< b` with `died_at >= b`.
- For `try_break(b)`, the per-class winners are computed exactly as before (same `minimal_demerits`, same `<=` tie rule, same `awful_bad` pruning, same `adj_demerits` cutoff, same line-number class handling). The new records created at `b` are appended to a per-breakpoint list.
- Keep an array `bp[0..m]` of breakpoints in order, each holding its created records and the width prefix (`act_width` registers) at that point.

### 8.4 Resuming after an edit at node `e`

1. Find the last breakpoint `b0` such that the nodes up to `b0` **and its look-ahead (§837)** end before `e`. In practice: the last legal breakpoint before the glue before the edited word (so back up one word to be safe: editing a glue changes legality of the break just before it; editing text next to a discardable run changes `break_width`).
2. Discard all breakpoints after `b0`. For records alive at `b0`, reset any `died_at >= b0+1` to ∞ (they were killed at positions after the edit, which may no longer hold).
3. Recompute the prefix `alpha` registers at `b0` (stored) and continue the scan from node `b0`.
4. Run the same loop to the end of the paragraph (§863 loop body, §873-875).
5. `post_line_break`: follow `prev` from the best final record.

Cost model for the common case: **typing at the end of a paragraph** touches only the final word: one or two `try_break` calls × the number of active records (bounded by the tolerance window and 4 fitness classes per line class: typically 10-30). Typing in the middle costs O(rest of paragraph).

### 8.5 Early stop ("resynchronisation")

After an edit that does not change width by a lot, the DP state often **converges** back to the old one. If at some breakpoint `b'` after the edit the new set of alive records is equivalent to the old set at the corresponding breakpoint `b` (same line classes, fitness, relative `total_demerits`, and same relative `alpha` differences), then everything after `b'` would be identical to the old computation up to a constant shift in widths and demerits. The old records after `b` can be reused, and only the width offset (the inserted/deleted width) needs to be applied to the stored `alpha` (or stored relative to the breakpoint's own α) and the new best path stitched from the new prefix to the old suffix.
- Exactness: the final answer picks the minimum `total_demerits` over alive records. A uniform shift of all demerits preserves the argmin; the **tie rule** (`<=`, §855; `<` in §874) depends only on ordering within the list, so keep the order.
- Practical test: compare (line_number class, fitness, total_demerits − min_demerits, α − min_α) tuples. When only one record is alive (after a forced break), resync is immediate.
- This is an optimisation to add after the basic prefix-reuse works.

### 8.6 Is "re-break only from the changed line onward" correct?

**Not in general.** The optimum is global: a change late in the paragraph can alter earlier breaks, because the last lines' costs add to the total and different early choices lead to different last-line fits. In real text the earlier breaks usually don't change, but sometimes they do ("rivers" shift). TeX gives the globally optimal result, and that is what "true TeX WYSIWYG" means. So:
- **Exact approach (recommended):** keep all prefix DP state; on an edit, resume from `b0` as in §8.4 and then backtrack the best path from the end. Lines whose breakpoints and content are unchanged keep their cached `hpack` boxes; only changed lines get re-packed. This gives output identical to a full TeX run.
- **Heuristic approach:** fix the earlier line breaks and re-break from the edited line only. Cheaper but not TeX-exact; it can produce slightly different paragraphs than TeX when the optimum would change. Not recommended given the plan's emphasis on TeX fidelity.

### 8.7 Things that complicate incrementality (and how to handle them)

- **Three passes (§863):** the pass that succeeds depends on `threshold`. Keep a separate cache per pass. After an edit, re-run pass 1 incrementally; if pass 1 fails at some position, pass 2's cache (with hyphenation) is also resumed incrementally. The failure position of pass 1 is itself state (the active list became empty at `cur_p`).
- **Hyphenation (pass 2) mutates the hlist** (§903). Two safe options: (a) copy the paragraph list per pass; (b) represent hyphenation as separate per-word cache keyed by the word's characters, font and context (the `hu[0]` init char and `bchar`), because `hyphenate` is a pure function of those. Edits then invalidate only the words they touch. Also, TeX only hyphenates words that pass 2 reaches before its active list dies, so a cached hyphenation of a word beyond the failure point is harmless but might be unused.
- **Look-ahead (§837)** after each break and the discretionary `replace_count` skip mean a breakpoint record is invalidated by edits to the nodes right after it.
- **`line_number` classes (§819, §850):** when `looseness != 0`, `easy_line = max_halfword` and **line number is part of the DP state**; the number of active records grows (one per line number per fitness). Fine for correctness, slower. When `looseness = 0` the lines past `easy_line` merge.
- **Changing global parameters** (`hsize`, indents, penalties, tolerance, font size) invalidates everything: full recompute.
- **Memory:** records are small (≈ 80 bytes with 6×int64). A 2000-word paragraph with ~20 records per breakpoint is ~3 MB at the very most; typically far less.
- **Char widths:** the per-char loop (§867) is the actual hot loop on a full run. Prefix width sums per word (cache of `α` at each glue) make the resume point O(1) to find. Word widths can be cached by (font, string).

### 8.8 Alternatives to full prefix caching

- **Sliding limits:** because a feasible line must be within `threshold` badness, a record can only be alive for a bounded number of following breakpoints (a "window"). Edits can only affect records that were alive at the edit point, so the amount of state needed at each breakpoint is bounded.
- **Per-line caching only:** cache the final line boxes. When the best path is unchanged on a line, reuse its `hpack`ed box. This helps drawing time but not DP time.
- **Parallelism:** the DP is sequential across breakpoints; the only independent work is per-word (width measurement, hyphenation lookup, lig/kern reconstitution), which could be pre-computed in parallel for a whole document at load time. Within one keystroke the work is too small to be worth threading.

---

## 9. Facts to port exactly (checklist)

1. `badness` with integer constants 297, 7230584, 1663497, 1290, 2^17/2^18 rounding (§108).
2. Fitness thresholds: `b>99` very_loose, `b>12` loose (stretching); `b>12` tight (shrinking); infinite stretch → `b=0`, decent.
3. `shortfall>7230584 and cur_active_width[2]<1663497` → `b=inf_bad`, very_loose, without calling `badness` (§852).
4. Shrink overflow: `−shortfall > shrink` → `b = inf_bad+1` (deactivates node, not feasible).
5. Demerits formula incl. `d>=10000 → 10^8`, penalty squares with sign rule, double/final hyphen demerits, `adj_demerits` when fitness jumps by >1 (§859).
6. Tie rule `<=` in `minimal_demerits` (§855), `<` for the final `best_bet` (§874).
7. `minimum_demerits + |adj_demerits|` cutoff (§836).
8. Final pass: artificial demerits only when the sole active node would otherwise die (§854).
9. Break legality (§866-868) and what is discarded after a break (§837, §879) must match each other.
10. Infinite-shrink glue is clipped (`finite_shrink`, §826).
11. `\parfillskip` appended, trailing glue turned into `penalty(10000)` (§816).
12. Line penalties (§890): `inter_line_penalty`, `club_penalty` on the first line, `final_widow_penalty` on the second-to-last, `broken_penalty` after a disc break.
13. Hyphenation conditions (§896-899), `l_hyf`/`r_hyf`, 63-letter limit, exception lookup before patterns, odd = hyphen.
14. Integer arithmetic: all in 32-bit ints in TeX (with the deltas avoiding overflow); an absolute prefix-sum redesign must use 64-bit.

---

## 10. Typing at the end of a paragraph: no safe shortcut (checked 2026-11-30)

Idea: while the user types into the last line and it still fits within `\hsize`, keep the earlier breaks and re-break only when the last line overflows. It is *not* exact. A simulation (random ragged-right paragraphs typed one letter at a time, about a million keystrokes, comparing the shortcut with a full `line_break` at each keystroke) found about 1 keystroke in 1000 where TeX breaks differently, affecting roughly a quarter of the paragraphs. In every case TeX's answer had *more* lines: it moves a word down before the last line is full. The cause is `\adjdemerits`: if the line above the last is very loose (fitness 0) and the last line is decent (2), the pair costs an extra 10000, and a new breakpoint in the freshly typed text can make a cheaper arrangement with one more line. With `\adjdemerits=0` the shortcut never failed.

A full break of a paragraph of about 100 words takes about 3 microseconds, so TX re-breaks the edited paragraph on every keystroke and keeps only unchanged paragraphs (and word widths) from before.
