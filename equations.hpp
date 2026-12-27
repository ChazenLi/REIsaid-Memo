#pragma once
#include <string_view>
#include <cmath>
namespace equations {
using SV = std::wstring_view;
using Layout = ComPtr<IDWriteTextLayout>;
struct Unsupported {};
void require(bool ok) {
    if (!ok)
        throw Unsupported{};
}
Layout typeset(SV text, float size, float width, const wchar_t *face, bool italic = false,
               bool bold = false) {
    ComPtr<IDWriteTextFormat> f;
    Layout l;
    require(SUCCEEDED(fonts->CreateTextFormat(face, nullptr,
                                              bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                              italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
                                              DWRITE_FONT_STRETCH_NORMAL, size, L"zh-CN", &f)));
    require(SUCCEEDED(fonts->CreateTextLayout(text.data(), UINT32(text.size()), f.Get(), width, 100000, &l)));
    return l;
}
// Formula coordinates use the writing baseline as y=0. No device brushes in cached layouts.
struct Mark {
    Layout text;
    float x, y, x2 = 0, y2 = 0, weight = 1;
};
struct Box {
    float w = 0, up = 0, down = 0;
    vector<Mark> marks;
    void put(Box b, float x, float y) {
        up = max(up, b.up - y);
        down = max(down, b.down + y);
        w = max(w, x + b.w);
        for (auto &m : b.marks) {
            m.x += x;
            m.y += y;
            if (!m.text) {
                m.x2 += x;
                m.y2 += y;
            }
            marks.push_back(std::move(m));
        }
    }
    void rule(float x, float y, float x2, float y2, float thick = 1.15f) {
        marks.push_back({{}, x, y, x2, y2, thick});
        up = max(up, -min(y, y2) + thick / 2);
        down = max(down, max(y, y2) + thick / 2);
        w = max(w, max(x, x2));
    }
    void draw(ID2D1RenderTarget *d, ID2D1SolidColorBrush *ink, float x, float y, float zoom = 1) const {
        D2D1_MATRIX_3X2_F old;
        d->GetTransform(&old);
        auto base = Matrix3x2F::Scale(zoom, zoom) * Matrix3x2F::Translation(x, y) * old;
        d->SetTransform(base);
        for (auto &m : marks) {
            if (m.text) {
                if (m.weight != 1)
                    d->SetTransform(Matrix3x2F::Scale(1, m.weight, Point2F(m.x, m.y)) * base);
                d->DrawTextLayout(Point2F(m.x, m.y), m.text.Get(), ink, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP);
                if (m.weight != 1)
                    d->SetTransform(base);
            } else
                d->DrawLine(Point2F(m.x, m.y), Point2F(m.x2, m.y2), ink, m.weight);
        }
        d->SetTransform(old);
    }
};
Box glyph(SV s, float em, bool italic = false, bool bold = false) {
    auto l = typeset(s, em, 10000, italic || bold ? L"Cambria" : L"Cambria Math", italic, bold);
    DWRITE_LINE_METRICS lm{};
    UINT32 count = 0;
    DWRITE_TEXT_METRICS tm{};
    require(SUCCEEDED(l->GetLineMetrics(&lm, 1, &count)) && count == 1 && SUCCEEDED(l->GetMetrics(&tm)));
    DWRITE_OVERHANG_METRICS om{};
    require(SUCCEEDED(l->GetOverhangMetrics(&om)));
    float pad = max(om.left, 0.f);
    Box b;
    b.w = pad + max(tm.widthIncludingTrailingWhitespace, tm.layoutWidth + om.right);
    b.up = clamp(lm.baseline + om.top, .45f * em, 1.6f * em);
    b.down = clamp(tm.layoutHeight + om.bottom - lm.baseline, .045f * em, .8f * em);
    b.marks.push_back({l, pad, -lm.baseline});
    return b;
}
Box fence(Box body, SV left, SV right, float em) {
    Box row;
    float half = max({em * .46f, body.up - em * .25f, body.down + em * .25f});
    auto side = [&](SV s) {
        if (s.empty() || s == L".")
            return;
        Box b = glyph(s, em);
        float z = half * 2 / (b.up + b.down);
        b.marks[0].weight = z;
        b.marks[0].y *= z;
        b.up *= z;
        b.down *= z;
        float offset = b.up - half - em * .25f;
        row.put(std::move(b), row.w, offset);
    };
    side(left);
    row.put(std::move(body), row.w + 1, 0);
    row.w += 1;
    side(right);
    return row;
}
const map<SV, SV> symbols = {{L"alpha", L"α"},
                             {L"beta", L"β"},
                             {L"gamma", L"γ"},
                             {L"delta", L"δ"},
                             {L"epsilon", L"ϵ"},
                             {L"varepsilon", L"ε"},
                             {L"zeta", L"ζ"},
                             {L"eta", L"η"},
                             {L"theta", L"θ"},
                             {L"vartheta", L"ϑ"},
                             {L"iota", L"ι"},
                             {L"kappa", L"κ"},
                             {L"lambda", L"λ"},
                             {L"mu", L"μ"},
                             {L"nu", L"ν"},
                             {L"xi", L"ξ"},
                             {L"pi", L"π"},
                             {L"rho", L"ρ"},
                             {L"varrho", L"ϱ"},
                             {L"sigma", L"σ"},
                             {L"tau", L"τ"},
                             {L"upsilon", L"υ"},
                             {L"phi", L"ϕ"},
                             {L"varphi", L"φ"},
                             {L"chi", L"χ"},
                             {L"psi", L"ψ"},
                             {L"omega", L"ω"},
                             {L"Gamma", L"Γ"},
                             {L"Delta", L"Δ"},
                             {L"Theta", L"Θ"},
                             {L"Lambda", L"Λ"},
                             {L"Xi", L"Ξ"},
                             {L"Pi", L"Π"},
                             {L"Sigma", L"Σ"},
                             {L"Upsilon", L"Υ"},
                             {L"Phi", L"Φ"},
                             {L"Psi", L"Ψ"},
                             {L"Omega", L"Ω"},
                             {L"partial", L"∂"},
                             {L"nabla", L"∇"},
                             {L"sum", L"∑"},
                             {L"prod", L"∏"},
                             {L"int", L"∫"},
                             {L"iint", L"∬"},
                             {L"iiint", L"∭"},
                             {L"oint", L"∮"},
                             {L"infty", L"∞"},
                             {L"times", L"×"},
                             {L"div", L"÷"},
                             {L"cdot", L"⋅"},
                             {L"pm", L"±"},
                             {L"mp", L"∓"},
                             {L"le", L"≤"},
                             {L"leq", L"≤"},
                             {L"ge", L"≥"},
                             {L"geq", L"≥"},
                             {L"ne", L"≠"},
                             {L"neq", L"≠"},
                             {L"equiv", L"≡"},
                             {L"approx", L"≈"},
                             {L"simeq", L"≃"},
                             {L"sim", L"∼"},
                             {L"propto", L"∝"},
                             {L"ll", L"≪"},
                             {L"gg", L"≫"},
                             {L"to", L"→"},
                             {L"rightarrow", L"→"},
                             {L"leftarrow", L"←"},
                             {L"leftrightarrow", L"↔"},
                             {L"Rightarrow", L"⇒"},
                             {L"Leftrightarrow", L"⇔"},
                             {L"implies", L"⇒"},
                             {L"iff", L"⇔"},
                             {L"mapsto", L"↦"},
                             {L"in", L"∈"},
                             {L"notin", L"∉"},
                             {L"subset", L"⊂"},
                             {L"subseteq", L"⊆"},
                             {L"cup", L"∪"},
                             {L"cap", L"∩"},
                             {L"emptyset", L"∅"},
                             {L"exists", L"∃"},
                             {L"forall", L"∀"},
                             {L"land", L"∧"},
                             {L"lor", L"∨"},
                             {L"neg", L"¬"},
                             {L"perp", L"⊥"},
                             {L"top", L"⊤"},
                             {L"ldots", L"…"},
                             {L"dots", L"…"},
                             {L"cdots", L"⋯"},
                             {L"vdots", L"⋮"},
                             {L"ddots", L"⋱"},
                             {L"circ", L"∘"},
                             {L"prime", L"′"},
                             {L"otimes", L"⊗"},
                             {L"oplus", L"⊕"},
                             {L"odot", L"⊙"},
                             {L"ell", L"ℓ"},
                             {L"hbar", L"ℏ"},
                             {L"ast", L"∗"},
                             {L"star", L"⋆"},
                             {L"langle", L"⟨"},
                             {L"rangle", L"⟩"},
                             {L"lceil", L"⌈"},
                             {L"rceil", L"⌉"},
                             {L"lfloor", L"⌊"},
                             {L"rfloor", L"⌋"},
                             {L"lbrace", L"{"},
                             {L"rbrace", L"}"},
                             {L"mid", L"∣"},
                             {L"vert", L"|"},
                             {L"lvert", L"|"},
                             {L"rvert", L"|"},
                             {L"|", L"‖"},
                             {L"Vert", L"‖"},
                             {L"lVert", L"‖"},
                             {L"rVert", L"‖"},
                             {L"%", L"%"},
                             {L"{", L"{"},
                             {L"}", L"}"},
                             {L"_", L"_"},
                             {L"$", L"$"},
                             {L"&", L"&"}};
bool letter(wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); }
bool oneOf(SV s, initializer_list<SV> items) { return find(items.begin(), items.end(), s) != items.end(); }
struct Parser {
    SV s;
    bool display;
    size_t pos = 0;
    int depth = 0;
    wchar_t at() const { return pos < s.size() ? s[pos] : 0; }
    void space() {
        while (at() && iswspace(at()))
            ++pos;
    }
    bool eat(SV t) {
        space();
        if (!s.substr(pos).starts_with(t))
            return false;
        if (letter(t.back()) && pos + t.size() < s.size() && letter(s[pos + t.size()]))
            return false;
        pos += t.size();
        return true;
    }
    SV token() {
        space();
        require(at() != 0);
        size_t p = pos++;
        if (IS_HIGH_SURROGATE(s[p]) && IS_LOW_SURROGATE(at())) {
            ++pos;
            return s.substr(p, 2);
        }
        if (s[p] != L'\\')
            return s.substr(p, 1);
        require(at() != 0);
        p = pos++;
        if (letter(s[p]))
            while (letter(at()))
                ++pos;
        return s.substr(p, pos - p);
    }
    SV literal() {
        require(eat(L"{"));
        size_t p = pos;
        while (at() && at() != L'}') {
            require(at() != L'{' && at() != L'\\');
            ++pos;
        }
        auto result = s.substr(p, pos - p);
        require(eat(L"}"));
        return result;
    }
    SV delimiter() {
        SV t = token();
        if (symbols.contains(t))
            t = symbols.at(t);
        require(t.size() == 1 && SV(L".()[]{}|‖⟨⟩⌈⌉⌊⌋").find(t[0]) != SV::npos);
        return t;
    }
    Box table(float em) {
        SV name = literal();
        bool align = oneOf(name, {L"aligned", L"align", L"align*", L"split"});
        bool cases = name == L"cases";
        require(align || cases ||
                oneOf(name, {L"matrix", L"pmatrix", L"bmatrix", L"vmatrix", L"Vmatrix", L"gathered",
                             L"equation", L"equation*"}));
        vector<vector<Box>> grid(1);
        vector<float> widths;
        for (;;) {
            require(grid.size() <= 40);
            auto &line = grid.back();
            require(line.size() < 20);
            auto b = row(em);
            if (line.size() == widths.size())
                widths.push_back(0);
            widths[line.size()] = max(widths[line.size()], b.w);
            line.push_back(std::move(b));
            if (eat(L"&"))
                continue;
            if (eat(L"\\\\")) {
                grid.emplace_back();
                continue;
            }
            require(eat(L"\\end") && literal() == name);
            break;
        }
        Box body;
        float y = 0;
        for (auto &line : grid) {
            float x = 0, u = 0, d = 0;
            for (auto &b : line) {
                u = max(u, b.up);
                d = max(d, b.down);
            }
            y += u;
            for (size_t i = 0; i < line.size(); ++i) {
                float delta = widths[i] - line[i].w;
                float off = align ? (i % 2 ? 0 : delta) : cases ? 0 : delta / 2;
                body.put(std::move(line[i]), x + off, y);
                x += widths[i] + (align && !(i % 2) ? 0 : em * .8f);
            }
            y += d + em * .4f;
        }
        Box centered;
        float offset = -body.down / 2 - em * .25f;
        centered.put(std::move(body), 0, offset);
        if (cases)
            return fence(std::move(centered), L"{", L"", em);
        if (name == L"pmatrix")
            return fence(std::move(centered), L"(", L")", em);
        if (name == L"bmatrix")
            return fence(std::move(centered), L"[", L"]", em);
        if (name == L"vmatrix" || name == L"Vmatrix") {
            SV t = name == L"vmatrix" ? L"|" : L"‖";
            return fence(std::move(centered), t, t, em);
        }
        return centered;
    }

    Box atom(float em, bool &limits) {
        require(++depth <= 28);
        auto b = base(em, limits);
        --depth;
        return b;
    }
    Box arg(float em) {
        bool unused = false;
        return atom(em, unused);
    }
    Box base(float em, bool &limits) {
        space();
        bool cmd = at() == L'\\';
        SV t = token();
        if (!cmd && t == L"{") {
            auto b = row(em);
            require(eat(L"}"));
            return b;
        }
        if (!cmd)
            require(SV(L"}^_&#%$").find(t[0]) == SV::npos);
        if (cmd) {
            if (t == L"argmax" || t == L"argmin") {
                limits = display;
                return glyph(t == L"argmax" ? L"arg max" : L"arg min", em);
            }
            if (t == L"begin")
                return table(em);
            if (t == L"left") {
                auto left = delimiter();
                auto b = row(em);
                require(eat(L"\\right"));
                return fence(std::move(b), left, delimiter(), em);
            }
            if (oneOf(t, {L"frac", L"dfrac", L"tfrac", L"binom"})) {
                float sub = max(10.f, em * (t == L"tfrac" ? .75f : .91f));
                auto a = arg(sub);
                auto b = arg(sub);
                float w = max(a.w, b.w) + em * .34f, axis = -.25f * em, gap = .17f * em;
                Box f;
                float x = (w - a.w) / 2, y = axis - gap - a.down;
                f.put(std::move(a), x, y);
                x = (w - b.w) / 2;
                y = axis + gap + b.up;
                f.put(std::move(b), x, y);
                f.w = w;
                if (t == L"binom")
                    return fence(std::move(f), L"(", L")", em);
                f.rule(0, axis, w, axis, max(1.f, em * .059f));
                return f;
            }
            if (t == L"sqrt") {
                Box index;
                if (eat(L"[")) {
                    index = row(max(10.f, em * .65f), true);
                    require(eat(L"]"));
                }
                auto a = arg(em);
                Box b;
                float x = max(0.f, index.w - .22f * em), bottom = a.down + .04f * em,
                      top = -max(.67f * em, a.up) - .14f * em;
                float mid = (bottom + top) * .5f;
                b.put(std::move(index), 0, mid - 2);
                b.rule(x, mid + 2, x + .16f * em, mid);
                b.rule(x + .16f * em, mid, x + .35f * em, bottom, 1.8f);
                b.rule(x + .35f * em, bottom, x + .61f * em, top);
                b.rule(x + .61f * em, top, x + .79f * em + a.w, top);
                b.put(std::move(a), x + .72f * em, 0);
                return b;
            }
            if (oneOf(t, {L"bar", L"overline", L"underline", L"hat", L"widehat", L"vec", L"dot", L"ddot",
                          L"tilde", L"widetilde"})) {
                auto b = arg(em);
                float y = t == L"underline" ? b.down + 2 : -b.up - 2;
                if (oneOf(t, {L"hat", L"widehat"})) {
                    b.rule(0, y, b.w / 2, y - 3);
                    b.rule(b.w / 2, y - 3, b.w, y);
                } else if (oneOf(t, {L"dot", L"ddot", L"tilde", L"widetilde"})) {
                    auto a = glyph(t == L"dot" ? L"·" : t == L"ddot" ? L"··" : L"∼", em * .8f);
                    float x = (b.w - a.w) / 2;
                    b.put(std::move(a), x, y + em * .12f);
                } else {
                    b.rule(0, y, b.w, y);
                    if (t == L"vec") {
                        b.rule(b.w - 3, y - 2, b.w, y);
                        b.rule(b.w - 3, y + 2, b.w, y);
                    }
                }
                return b;
            }
            if (t == L"mathcal") {
                space();
                SV a = at() == L'{' ? literal() : token();
                require(a.size() == 1 && a[0] >= L'A' && a[0] <= L'Z');
                static constexpr SV script[] = {L"𝒜", L"ℬ", L"𝒞", L"𝒟", L"ℰ", L"ℱ", L"𝒢", L"ℋ", L"ℐ",
                                                L"𝒥", L"𝒦", L"ℒ", L"ℳ", L"𝒩", L"𝒪", L"𝒫", L"𝒬", L"ℛ",
                                                L"𝒮", L"𝒯", L"𝒰", L"𝒱", L"𝒲", L"𝒳", L"𝒴", L"𝒵"};
                return glyph(script[a[0] - L'A'], em);
            }
            if (t == L"mathbb") {
                space();
                SV a = at() == L'{' ? literal() : token();
                require(a.size() == 1);
                auto i = SV(L"RCNQZPE").find(a[0]);
                require(i != SV::npos);
                return glyph(SV(L"ℝℂℕℚℤℙ𝔼").substr(i, i == 6 ? 2 : 1), em);
            }
            if (oneOf(t, {L"boldsymbol", L"bm"})) {
                require(eat(L"{"));
                space();
                bool command = at() == L'\\';
                auto a = token();
                if (command) {
                    require(symbols.contains(a));
                    a = symbols.at(a);
                }
                require(eat(L"}"));
                return glyph(a, em, true, true);
            }
            if (oneOf(t, {L"mathrm", L"mathbf", L"text", L"operatorname", L"mathit", L"textrm", L"textbf",
                          L"mathsf", L"tag"})) {
                auto a = literal();
                require(a.find_first_of(L"^_") == SV::npos);
                if (t == L"tag")
                    return glyph(L"   (" + W(a) + L")", em * .85f);
                if (a.empty())
                    return {};
                return glyph(a, em, t == L"mathit", t == L"mathbf" || t == L"textbf");
            }
            if (oneOf(t, {L"!", L",", L";", L":", L" ", L"quad", L"qquad", L"enspace", L"thinspace",
                          L"displaystyle", L"textstyle", L"big", L"Big", L"bigl", L"bigr"})) {
                Box b;
                b.w = em * (t == L"!"                        ? -.12f
                            : t == L"quad"                   ? 1.f
                            : t == L"qquad"                  ? 2.f
                            : t == L"enspace"                ? .5f
                            : t == L"," || t == L"thinspace" ? .16f
                            : t.size() == 1                  ? .28f
                                                             : 0.f);
                return b;
            }
            if (oneOf(t, {L"sin",  L"cos",  L"tan", L"cot", L"arcsin", L"arccos", L"arctan", L"sinh",
                          L"cosh", L"tanh", L"log", L"ln",  L"exp",    L"det",    L"dim",    L"arg",
                          L"lim",  L"min",  L"max", L"sup", L"inf",    L"Pr"})) {
                limits = display && oneOf(t, {L"lim", L"max", L"min", L"sup", L"inf"});
                auto b = glyph(t, em);
                b.w += em * .12f;
                return b;
            }
            require(symbols.contains(t));
            t = symbols.at(t);
        }
        if (t == L"-")
            t = L"−";
        if (t == L"'")
            t = L"′";
        limits = display && oneOf(t, {L"∑", L"∏"});
        bool big = oneOf(t, {L"∑", L"∏", L"∫", L"∬", L"∭", L"∮"});
        float pad = SV(L"+−=<>≤≥≠±∓∝≈∼≃≡≪≫⋅×÷→←↔⇒⇔∈∉⊂⊆⊗⊕∪∩").find(t[0]) != SV::npos ? em * .16f : 0;
        bool italic = t.size() == 1 && letter(t[0]);
        auto a = glyph(t, big ? em * (display ? 1.45f : 1.12f) : em, italic);
        Box b;
        float y = big ? (a.up - a.down) * .5f - em * .25f : 0;
        b.put(std::move(a), pad, y);
        b.w += pad + (italic ? .45f : t == L"," ? em * .16f : 0);
        return b;
    }
    Box row(float em, bool square = false) {
        Box out;
        while (true) {
            space();
            if (!at() || at() == L'}' || at() == L'&' || (square && at() == L']') ||
                s.substr(pos).starts_with(L"\\\\") || s.substr(pos).starts_with(L"\\end{") ||
                (s.substr(pos).starts_with(L"\\right") && !s.substr(pos).starts_with(L"\\rightarrow")))
                break;
            bool limits = false;
            auto b = atom(em, limits);
            if (eat(L"\\limits"))
                limits = true;
            else if (eat(L"\\nolimits"))
                limits = false;
            Box lo, hi;
            space();
            while (at() == L'_' || at() == L'^') {
                auto &slot = s[pos++] == L'_' ? lo : hi;
                require(!slot.w);
                slot = arg(max(10.f, em * .71f));
                space();
            }
            if (limits && (lo.w || hi.w)) {
                float w = max({lo.w, b.w, hi.w}), x = out.w;
                float a = -b.up - hi.down - 2, d = b.down + lo.up + 2;
                out.put(std::move(b), x + (w - b.w) / 2, 0);
                if (hi.w)
                    out.put(std::move(hi), x + (w - hi.w) / 2, a);
                if (lo.w)
                    out.put(std::move(lo), x + (w - lo.w) / 2, d);
                out.w = x + w + 2;
            } else {
                float a = -max({em * .44f, b.up - em * .24f, hi.down + em * .27f});
                float d = max({em * .24f, b.down + em * .12f, lo.up - em * .27f});
                if (hi.w && lo.w)
                    d = max(d, a + hi.down + lo.up + 2);
                float x = out.w + b.w;
                if (b.w < 0) {
                    out.w = max(0.f, x);
                    continue;
                }
                out.put(std::move(b), out.w, 0);
                if (hi.w)
                    out.put(std::move(hi), x + .6f, a);
                if (lo.w)
                    out.put(std::move(lo), x + .6f, d);
            }
        }
        return out;
    }
    Box parse() {
        require(s.size() <= 1800);
        Box b = row(display ? 21.f : 17.5f);
        space();
        require(pos == s.size() && !b.marks.empty());
        return b;
    }
};

// Reserve inline space in DirectWrite. Paint after layout so the formula shares
// the same clipping, scroll offset and transforms as the paragraph.
class Slot final : public IDWriteInlineObject {
    ULONG refs = 1;
    DWRITE_INLINE_OBJECT_METRICS size;

  public:
    Slot(const Box &b) : size{b.w + 5, b.up + b.down + 7, b.up + 3.5f, FALSE} {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **p) override {
        if (!p)
            return E_POINTER;
        *p = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(IDWriteInlineObject))
            return E_NOINTERFACE;
        *p = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        auto n = --refs;
        if (!n)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE Draw(void *, IDWriteTextRenderer *, FLOAT, FLOAT, BOOL, BOOL,
                                   IUnknown *) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetMetrics(DWRITE_INLINE_OBJECT_METRICS *m) override {
        *m = size;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetOverhangMetrics(DWRITE_OVERHANG_METRICS *m) override {
        *m = {};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetBreakConditions(DWRITE_BREAK_CONDITION *a,
                                                 DWRITE_BREAK_CONDITION *b) override {
        *a = *b = DWRITE_BREAK_CONDITION_NEUTRAL;
        return S_OK;
    }
};
struct Piece {
    unsigned index = 0;
    Box formula;
    float x = 0, y = 0;
};
struct Part {
    Layout paragraph;
    vector<Piece> pieces;
    float y = 0, h = 0, zoom = 1, offset = 0, overflow = 0;
};
struct Document {
    W source;
    bool streaming = false;
    vector<Part> parts;
    float width = 0, height = 0;
    int rendered = 0, failed = 0;
    void layout(SV input, float widthDip, bool pending) {
        if (source == input && width == widthDip && streaming == pending)
            return;
        *this = {};
        source = input;
        width = widthDip;
        streaming = pending;
        W prose;
        Part p;
        auto flush = [&] {
            prose = trim(std::move(prose));
            if (prose.empty())
                return;
            p.paragraph = typeset(prose, 16, width, L"Microsoft YaHei UI");
            for (auto &piece : p.pieces) {
                ComPtr<IDWriteInlineObject> slot;
                slot.Attach(new Slot(piece.formula));
                require(SUCCEEDED(p.paragraph->SetInlineObject(slot.Get(), {piece.index, 1})));
            }
            DWRITE_TEXT_METRICS metrics{};
            require(SUCCEEDED(p.paragraph->GetMetrics(&metrics)));
            for (auto &piece : p.pieces) {
                DWRITE_HIT_TEST_METRICS hit{};
                require(SUCCEEDED(
                    p.paragraph->HitTestTextPosition(piece.index, FALSE, &piece.x, &piece.y, &hit)));
                piece.x += 2.5f;
                piece.y += 3.5f + piece.formula.up;
            }
            p.y = height;
            p.h = metrics.height;
            height += p.h;
            parts.push_back(std::move(p));
            p = {};
            prose.clear();
        };
        auto append = [&](SV span) {
            if (prose.empty())
                while (!span.empty() && iswspace(span.front()))
                    span.remove_prefix(1);
            prose += span;
        };
        size_t start = 0, budget = 8000;
        for (size_t i = 0; i < input.size() && rendered + failed < 128;) {
            auto tail = input.substr(i);
            bool dollar = tail.starts_with(L"$"), block = tail.starts_with(L"\\[") || tail.starts_with(L"$$");
            if (tail.starts_with(L"\\$")) {
                i += 2;
                continue;
            }
            if (!dollar && !block && !tail.starts_with(L"\\(")) {
                ++i;
                continue;
            }
            SV close = dollar ? (block ? L"$$" : L"$") : (block ? L"\\]" : L"\\)");
            size_t first = i + close.size();
            if (dollar && !block && first < input.size() && iswspace(input[first])) {
                ++i;
                continue;
            }
            auto end = input.find(close, first);
            while (end != SV::npos && dollar && end > first && input[end - 1] == L'\\')
                end = input.find(close, end + 1);
            if (end == SV::npos) {
                if (pending && (!dollar || block)) {
                    append(input.substr(start, i - start));
                    prose += L" …";
                    start = input.size();
                    break;
                }
                if (!pending && !dollar) {
                    ++failed;
                }
                i = first;
                continue;
            }
            auto math = input.substr(first, end - first);
            if (dollar && !block && (math.empty() || iswspace(math.back()) || math.find(L'\n') != SV::npos)) {
                ++i;
                continue;
            }
            append(input.substr(start, i - start));
            start = end + close.size();
            try {
                require(math.size() <= budget);
                budget -= math.size();
                auto b = Parser{math, block}.parse();
                if (block || b.w + 8 > width) {
                    flush();
                    float inner = max(1.f, width - 24);
                    p.zoom = clamp(inner / b.w, .8f, 1.f);
                    p.overflow = max(0.f, b.w * p.zoom - inner);
                    if (p.overflow < .1f)
                        p.overflow = 0;
                    p.y = height + 7;
                    p.h = ceilf((b.up + b.down) * p.zoom) + 22;
                    p.pieces.push_back({0, std::move(b)});
                    height = p.y + p.h + 7 + (p.overflow > 0 ? 24 : 0);
                    parts.push_back(std::move(p));
                    p = {};
                } else {
                    p.pieces.push_back({unsigned(prose.size()), std::move(b)});
                    prose += L'\xfffc';
                }
                ++rendered;
            } catch (Unsupported &) {
                ++failed;
                append(input.substr(i, start - i));
            }
            i = start;
        }
        append(input.substr(start));
        flush();
    }
    bool pan(float x, float y, float direction, bool move) {
        for (auto &p : parts) {
            if (!p.overflow || y < p.y || y > p.y + p.h + 24)
                continue;
            if (!direction) {
                if (y < p.y + p.h || (x > 36 && x < width - 36))
                    return false;
                direction = x < 36 ? -1 : 1;
            }
            if (move)
                p.offset = clamp(p.offset + direction * width * .7f, 0.f, p.overflow);
            return true;
        }
        return false;
    }
    void draw(ID2D1RenderTarget *d, ID2D1SolidColorBrush *ink, float x, float top, float bottom) {
        for (auto &p : parts) {
            float y = top + p.y;
            if (y + p.h + 24 < 60 || y > bottom)
                continue;
            if (p.paragraph) {
                ink->SetColor(ColorF(outline));
                d->DrawTextLayout(Point2F(x, y), p.paragraph.Get(), ink);
                ink->SetColor(ColorF(0x123c79));
                for (auto &t : p.pieces)
                    t.formula.draw(d, ink, x + t.x, y + t.y);
            } else {
                auto &b = p.pieces.front().formula;
                ink->SetColor(ColorF(0xe1efff));
                d->FillRoundedRectangle(RoundedRect(RectF(x, y, x + width, y + p.h), 7, 7), ink);
                ink->SetColor(ColorF(0x4683cd));
                d->FillRoundedRectangle(RoundedRect(RectF(x, y + 6, x + 3, y + p.h - 6), 1.5f, 1.5f), ink);
                d->PushAxisAlignedClip(RectF(x + 8, y, x + width - 8, y + p.h), D2D1_ANTIALIAS_MODE_ALIASED);
                ink->SetColor(ColorF(navy));
                b.draw(d, ink, x + max(12.f, (width - b.w * p.zoom) / 2) - p.offset, y + 11 + b.up * p.zoom,
                       p.zoom);
                d->PopAxisAlignedClip();
                if (p.overflow > 0) {
                    float mid = y + p.h + 12;
                    for (int dir : {-1, 1}) {
                        float a = dir < 0 ? x + 14 : x + width - 14;
                        ink->SetColor(
                            ColorF((dir < 0 ? p.offset > 0 : p.offset < p.overflow) ? blue : 0x98b7d7));
                        for (int sign : {-1, 1})
                            d->DrawLine(Point2F(a + dir * 3, mid), Point2F(a - dir * 2, mid + sign * 5), ink,
                                        2);
                    }
                    float track = width - 72, thumb = max(14.f, track * width / (width + p.overflow));
                    ink->SetColor(ColorF(0xc2d8f0));
                    d->DrawLine(Point2F(x + 36, mid), Point2F(x + width - 36, mid), ink, 2);
                    float a = x + 36 + (track - thumb) * p.offset / p.overflow;
                    ink->SetColor(ColorF(blue));
                    d->DrawLine(Point2F(a, mid), Point2F(a + thumb, mid), ink, 3);
                }
            }
        }
    }
};
bool marked(SV s) {
    return s.find(L"\\(") != SV::npos || s.find(L"\\[") != SV::npos ||
           (s.find(L'$') != SV::npos && s.find(L'$') != s.rfind(L'$'));
}
} // namespace equations
