# Fonts built into TX

TX carries these fonts so that a document set in them looks the same, and breaks into
the same lines, on the Mac, Linux and Windows.

| Files | Family | Look-alike of | Licence |
| --- | --- | --- | --- |
| texgyretermes-*.otf | TeX Gyre Termes | Times | GUST Font License |
| texgyrepagella-*.otf | TeX Gyre Pagella | Palatino | GUST Font License |
| texgyreheros-*.otf | TeX Gyre Heros | Helvetica | GUST Font License |
| texgyrecursor-*.otf | TeX Gyre Cursor | Courier | GUST Font License |
| lmroman10-*.otf | Latin Modern Roman | Computer Modern (TeX's own) | GUST Font License |
| latinmodern-math.otf | Latin Modern Math | TeX's math fonts (cmmi, cmsy, cmex) | GUST Font License |
| texgyretermes-math.otf, texgyrepagella-math.otf | TeX Gyre Termes Math, Pagella Math | math to go with Times and Palatino | GUST Font License |

The math fonts carry an OpenType MATH table, which TX's formulas are set from
(layout/MathFont.h). They aren't offered for text.

TeX Gyre Termes, Pagella, Heros, Cursor: Copyright (C) 2006-2018 Bogusław Jackowski,
Janusz M. Nowacki and others (Vietnamese characters in Pagella by Hàn Thế Thành).
Latin Modern Roman: Copyright (C) 2003-2009 Bogusław Jackowski and Janusz M. Nowacki.
Latin Modern Math, TeX Gyre Termes Math, TeX Gyre Pagella Math: Copyright (C) 2012-2014
Bogusław Jackowski, Piotr Strzelczyk and Piotr Pianowski.
All from the GUST e-foundry, http://www.gust.org.pl/projects/e-foundry/ (each font's
own notice is in its name table).

The GUST Font License (http://www.gust.org.pl/fonts/licenses/GUST-FONT-LICENSE.txt)
is the LaTeX Project Public License applied to fonts: the files may be copied and
distributed freely as long as they are not modified. They are copied here unchanged. The license is in GUST-FONT-LICENSE.txt, and the LPPL
it refers to in LPPL-1.3c.txt.
