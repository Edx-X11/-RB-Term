#!/usr/bin/env python3
"""
Builds the RB-Term website, term.etworks.xyz (GitHub Pages), into _site/.

  python3 site/build.py [--release release.json] [--shots DIR] [--out _site]

--release  GitHub's JSON for the latest release (optional)
--shots    rb-term-rose.png and rb-term-dawn.png, taken by the build that makes the site (optional)

The guide pages come from wiki/*.md, so the site and the wiki never disagree. Needs Python 3.10+,
Pillow and the `markdown` package. The look (site/static) is shared with plane.etworks.xyz and
os.etworks.xyz.
"""
import argparse
import html
import json
import re
import shutil
from pathlib import Path

import markdown

ROOT = Path(__file__).resolve().parent.parent
REPO = "Edx-X11/-RB-Term"
SITE_URL = "https://term.etworks.xyz/"
RELEASES = f"https://github.com/{REPO}/releases"

GUIDE = [  # (wiki file, page, nav title, description, group)
    ("Getting-Started.md", "getting-started.html", "Get started",
     "Install RB-Term on Windows, macOS or Linux, and find your way round tabs, splits and the drop-down terminal.", "Use it"),
    ("Profiles.md", "profiles.html", "Profiles",
     "Your shell, RBIScript, the RBI Kernel, serial ports, TCP and your own profiles.", "Use it"),
    ("The-RBI-Kernel.md", "rbi-kernel.html", "The RBI Kernel",
     "Boot the RBI Kernel in QEMU in a tab, or talk to a PC running it over a serial cable.", "Use it"),
    ("Keyboard-Shortcuts.md", "shortcuts.html", "Keyboard shortcuts", "Every RB-Term shortcut.", "Use it"),
    ("Settings.md", "settings.html", "Settings", "Colours, glass, fonts, scrollback and the settings file.", "Use it"),
    ("Building-and-Testing.md", "building.html", "Building and testing",
     "Build RB-Term on Linux, Windows and macOS, how it fits together, and how CI tests it.", "Project"),
    ("FAQ.md", "faq.html", "FAQ", "Answers about blur, F12, fonts and macOS.", "Project"),
    ("Roadmap.md", "roadmap.html", "Roadmap", "What RB-Term does now and what comes next.", "Project"),
]
WIKI_LINKS = {Path(f).stem.replace("-", " "): page for f, page, _, _, _ in GUIDE}
WIKI_LINKS["Home"] = "index.html"


def esc(s: str) -> str:
    return html.escape(s, quote=True)


def code_block(code: str, lang: str = "sh") -> str:
    label = {"sh": "shell", "text": "output", "": "text"}.get(lang, lang)
    return f'<div class="code"><span class="code-lang">{esc(label)}</span><pre><code>{esc(code)}</code></pre></div>'


FENCE = re.compile(r"^```([\w-]*)\n(.*?)^```\s*$", re.M | re.S)


def render_markdown(text: str) -> str:
    blocks = {}

    def stash(m):
        key = f"CODEBLOCK{len(blocks)}X"
        blocks[key] = code_block(m.group(2).rstrip("\n"), m.group(1))
        return f"\n{key}\n"

    text = FENCE.sub(stash, text)
    text = re.sub(r"\[\[([^\]|]+)\|([^\]]+)\]\]",
                  lambda m: f"[{m.group(1)}]({WIKI_LINKS.get(m.group(2).replace('-', ' '), '#')})", text)
    text = re.sub(r"\[\[([^\]]+)\]\]", lambda m: f"[{m.group(1)}]({WIKI_LINKS.get(m.group(1), '#')})", text)
    body = markdown.markdown(text, extensions=["tables", "fenced_code", "sane_lists", "toc"],
                             extension_configs={"toc": {"permalink": False}})
    for key, value in blocks.items():
        body = body.replace(f"<p>{key}</p>", value).replace(key, value)
    return body




def jsonld(rel: dict | None) -> str:
    data = {
        "@context": "https://schema.org", "@type": "SoftwareApplication", "@id": SITE_URL + "#app",
        "name": "RB-Term", "alternateName": ["RBTerm", "RB Term"],
        "description": "A terminal for Linux, Windows, macOS and the RBI Kernel, in E_DX Rose: tabs, splits, a drop-down "
                       "terminal, glass, and profiles for your shell, RBIScript and the RBI Kernel's serial console.",
        "url": SITE_URL, "applicationCategory": "DeveloperApplication", "operatingSystem": "Linux, Windows, macOS",
        "isAccessibleForFree": True, "offers": {"@type": "Offer", "price": "0", "priceCurrency": "GBP"},
        "license": "https://opensource.org/licenses/MIT", "downloadUrl": RELEASES,
        "author": {"@type": "Person", "@id": "https://maddie.etworks.xyz/#me", "name": "Maddie/Matta",
                   "alternateName": ["E_DX", "Edx-X11"], "url": "https://maddie.etworks.xyz/",
                   "sameAs": ["https://github.com/Edx-X11", "https://etworks.xyz/"]},
        "sameAs": [f"https://github.com/{REPO}"],
    }
    if rel and rel.get("tag_name"):
        data["softwareVersion"] = rel["tag_name"].lstrip("v")
    return '\n<script type="application/ld+json">' + json.dumps(data, ensure_ascii=False).replace("</", "<\\/") + "</script>"


def page(title: str, body: str, current: str, description: str, extra_head: str = "", robots: str = "index, follow") -> str:
    nav = [("index.html", "Home"), ("getting-started.html", "Get started"), ("profiles.html", "Profiles"),
           ("rbi-kernel.html", "RBI Kernel"), ("docs.html", "Docs"), (f"https://github.com/{REPO}", "GitHub")]
    links = "".join(f'<a href="{href}"{" aria-current=\"page\"" if href == current else ""}>{label}</a>' for href, label in nav)
    full_title = "RB-Term: a terminal for Linux, Windows, macOS and the RBI Kernel" if current == "index.html" else f"{title} · RB-Term"
    canonical = SITE_URL + ("" if current == "index.html" else current)
    return f"""<!doctype html>
<html lang="en-GB">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{esc(full_title)}</title>
<meta name="description" content="{esc(description)}">
<meta name="robots" content="{robots}">
<meta name="theme-color" content="#160c12" media="(prefers-color-scheme: dark)">
<meta name="theme-color" content="#fbf4f5" media="(prefers-color-scheme: light)">
<script>try{{var t=localStorage.getItem('edx-theme');if(t==='light'||t==='dark')document.documentElement.dataset.theme=t}}catch(e){{}}</script>
<link rel="canonical" href="{canonical}">
<meta property="og:title" content="{esc(full_title)}">
<meta property="og:description" content="{esc(description)}">
<meta property="og:url" content="{canonical}">
<meta property="og:type" content="website">
<meta property="og:site_name" content="RB-Term">
<meta property="og:image" content="{SITE_URL}og.jpg">
<meta name="author" content="Maddie/Matta (E_DX)">{extra_head}
<link rel="icon" href="rb-term.svg" type="image/svg+xml">
<link rel="preload" href="fonts/SourceSans3.woff" as="font" type="font/woff" crossorigin>
<link rel="stylesheet" href="edx-load.css">
<script src="edx-load.js"></script>
<link rel="stylesheet" href="site.css">
<link rel="stylesheet" href="term.css">
</head>
<body>
<div class="edx-load follow-scheme" aria-hidden="true"><img src="rb-term.svg" width="112" height="112" alt=""><p>RB-Term<span>term.etworks.xyz</span></p><b><i></i></b></div>
<a class="skip" href="#main">Skip to content</a>
<header class="top">
  <a class="brand" href="index.html"><img class="brand-plane" src="rb-term.svg" width="26" height="26" alt=""> RB-Term</a>
  <nav aria-label="Site">{links}</nav>
  <div class="search" role="search">
    <input type="search" id="q" placeholder="Search the docs  /" aria-label="Search the docs" autocomplete="off">
    <div class="results" id="results" hidden></div>
  </div>
  <button class="theme" type="button" aria-label="Switch between dark and light" title="Dark / light">◐</button>
</header>
<main id="main">
{body}
</main>
<footer class="foot">
  <p>RB-Term is MIT licensed · made by <a href="https://maddie.etworks.xyz/">Maddie/Matta (E_DX)</a> for RBIndustries ·
  coloured with <a href="https://github.com/Edx-X11/E_DX-Rose">E_DX Rose</a> · the terminal of <a href="https://plane.etworks.xyz/">RBiPlaneDE</a> and <a href="https://os.etworks.xyz/">RBI OS</a> ·
  part of <a href="https://etworks.xyz/">etworks.xyz</a></p>
  <p><a href="https://github.com/{REPO}">Source</a> · <a href="{RELEASES}">Releases</a> ·
  <a href="https://github.com/{REPO}/wiki">Wiki</a> · <a href="https://github.com/{REPO}/issues">Report a problem</a></p>
</footer>
<script src="site.js"></script>
</body>
</html>
"""


FEATURES = [
    ("Windows, macOS and Linux", "One terminal on all three: a real pseudo-terminal through forkpty on Linux and macOS, and ConPTY on Windows 10 "
     "and 11, so vim, htop, PowerShell and WSL behave."),
    ("Made for the RBI Kernel", "Boot the RBI Kernel in QEMU with its console in a tab, or plug into a PC running it over "
     "a serial cable. Its colours come through, and you can type at its <code>rbi&gt;</code> prompt."),
    ("RBIScript built in", "A profile for the RBIScript REPL, and your shell can run gromfetch or baafetch when it opens."),
    ("Tabs and splits", "Tabs, side-by-side and stacked splits, each with its own profile."),
    ("Drop-down", "<code>rb-term --dropdown</code> slides a terminal down from the top of the screen; F12 shows and hides it."),
    ("E_DX Rose", "Rose by night, Rose Dawn by day, following your desktop. 24-bit colour, and a see-through background "
     "that KDE Plasma, Windows 11 and macOS blur."),
    ("A proper screen", "libvterm, the library behind Neovim's terminal, draws it: Unicode, wide characters, the mouse, "
     "bracketed paste and 10,000 lines of scrollback."),
    ("Tested on all of them", "Every change is built and tested on Arch Linux, Windows and macOS in CI, and run with a screenshot "
     "checked for the palette's colours."),
]


def release_box(rel: dict | None) -> tuple[str, str]:
    if not rel or not rel.get("tag_name"):
        return (f'<a class="btn ghost" href="{RELEASES}">Releases</a>',
                '<p class="small">The first release appears here as soon as it\'s built.</p>')
    version = rel["tag_name"].lstrip("v")
    assets = rel.get("assets", [])
    win = (next((a for a in assets if a.get("name", "").endswith("-windows-x64-setup.exe")), None)
           or next((a for a in assets if a.get("name", "").endswith("-windows-x64.zip")), None))
    mac = next((a for a in assets if a.get("name", "").endswith("-mac.dmg")), None)
    pkg = next((a for a in assets if a.get("name", "").endswith(".pkg.tar.zst")), None)
    links = []
    if win:
        links.append(f'<a href="{esc(win["browser_download_url"])}">Windows</a>')
    if mac:
        links.append(f'<a href="{esc(mac["browser_download_url"])}">macOS</a>')
    if pkg:
        links.append(f'<a href="{esc(pkg["browser_download_url"])}">Arch package</a>')
    extra = (": " + " · ".join(links)) if links else ""
    return (f'<a class="btn ghost" href="{esc(rel.get("html_url", RELEASES))}">Download {esc(version)}</a>',
            f'<p class="small">Latest release: <a href="{esc(rel.get("html_url", RELEASES))}">{esc(version)}</a>{extra}.</p>')


def home(rel: dict | None, shots: set) -> str:
    download, latest = release_box(rel)
    features = "".join(f'<article class="card"><h3>{t}</h3><p>{d}</p></article>' for t, d in FEATURES)
    if "rb-term-rose" in shots:
        visual = ('<img class="shot" src="shots/rb-term-rose.png" width="900" height="520" alt="RB-Term in Rose: a dark rose '
                  'window with tabs, showing the 16 terminal colours, true-colour bars and text.">')
    else:
        visual = code_block("rb-term --profile \"RBI Kernel (QEMU)\"\n\n[ ok ] Serial COM1 and the E_DX Rose screen are up.\n"
                            "[ ok ] Timer at 100 Hz and the PS/2 keyboard are on.\n\nrbi> about", "text")
    gallery = ""
    found = [(n, t) for n, t in (("rb-term-rose", "Rose, at night"), ("rb-term-dawn", "Rose Dawn, by day")) if n in shots]
    if found:
        gallery = ('<section aria-labelledby="shots"><h2 id="shots">Rose and Dawn</h2>'
                   '<p class="lede">Screenshots from the build that made this page: RB-Term on Arch Linux running a colour test.</p>'
                   '<div class="gallery">' + "".join(
                       f'<figure><img src="shots/{n}.png" loading="lazy" width="900" height="520" alt="RB-Term in {esc(t)}">'
                       f'<figcaption>{esc(t)}</figcaption></figure>' for n, t in found) + "</div></section>")
    return f"""
<section class="hero">
  <div class="hero-text">
    <p class="eyebrow">RBIndustries · RBI OS</p>
    <h1>A terminal for Linux, Windows, macOS and the RBI Kernel.</h1>
    <p class="lede">RB-Term runs your shell, the RBIScript REPL and the RBI Kernel's console in tabs and splits, in
    E_DX Rose, with a see-through blurred background and a drop-down mode.</p>
    <div class="actions"><a class="btn" href="getting-started.html">Get started</a>{download}
    <a class="btn ghost" href="rbi-kernel.html">With the RBI Kernel</a></div>
    {latest}
  </div>
  <div class="hero-code">{visual}</div>
</section>

<section class="install" aria-labelledby="install">
  <h2 id="install">Install it</h2>
  <p><strong>Windows:</strong> run <code>rb-term-…-windows-x64-setup.exe</code> from the <a href="{RELEASES}">latest release</a>.
  It installs for you alone or for everyone, and can add <em>Open RB-Term here</em> to Explorer.
  <strong>macOS:</strong> open <code>rb-term-…-mac.dmg</code> and drag RB-Term to Applications.
  <strong>Arch and CachyOS:</strong> from the <a href="https://packages.etworks.xyz/">RBI packages</a></p>
  {code_block("sudo pacman -S rb-term")}
  <p class="small">Other Linux: <a href="building.html">build it</a> with CMake and Qt 6.</p>
</section>

<section aria-labelledby="what">
  <h2 id="what">What it does</h2>
  <div class="cards">{features}</div>
</section>
{gallery}
<section class="band end" aria-labelledby="next">
  <h2 id="next">Where next</h2>
  <ul class="next">
    <li><a href="getting-started.html">Get started</a>: install it and find your way round</li>
    <li><a href="profiles.html">Profiles</a>: your shell, RBIScript, the RBI Kernel and your own</li>
    <li><a href="rbi-kernel.html">The RBI Kernel</a>: in QEMU, over TCP, or on a real PC</li>
    <li><a href="https://plane.etworks.xyz/">RBiPlaneDE</a>: the rose glass desktop RB-Term belongs to</li>
    <li><a href="https://os.etworks.xyz/">RBI OS</a>: the operating system and the kernel</li>
  </ul>
</section>
"""


def side_nav(current: str) -> str:
    out, group = [], None
    for _, p, t, _, g in GUIDE:
        if g != group:
            out.append(f'<p class="side-group">{g}</p>')
            group = g
        out.append(f'<a href="{p}"{" aria-current=\"page\"" if p == current else ""}>{t}</a>')
    out.append('<p class="side-group">More</p><a href="docs.html">All docs</a>')
    return "".join(out)


def guide_page(md_file: str, page_name: str) -> str:
    body = render_markdown((ROOT / "wiki" / md_file).read_text(encoding="utf-8"))
    toc_items = re.findall(r'<h2 id="([^"]+)">(.*?)</h2>', body)
    toc = ""
    if len(toc_items) > 2:
        toc = '<nav class="toc" aria-label="On this page"><p>On this page</p>' + "".join(
            f'<a href="#{i}">{re.sub("<[^>]+>", "", t)}</a>' for i, t in toc_items) + "</nav>"
    pages = [(p, t) for _, p, t, _, _ in GUIDE]
    i = [p for p, _ in pages].index(page_name)
    prev_link = f'<a class="prev" href="{pages[i - 1][0]}"><span>Previous</span>{pages[i - 1][1]}</a>' if i > 0 else "<span></span>"
    next_link = f'<a class="next" href="{pages[i + 1][0]}"><span>Next</span>{pages[i + 1][1]}</a>' if i + 1 < len(pages) else ""
    return f"""<div class="doc-layout">
<aside class="side"><nav aria-label="Guide">{side_nav(page_name)}</nav></aside>
<article class="doc">{body}
<nav class="pager" aria-label="Pages">{prev_link}{next_link}</nav>
<p class="edit"><a href="https://github.com/{REPO}/edit/main/wiki/{md_file}">Suggest a change to this page</a> · the same page is in the
<a href="https://github.com/{REPO}/wiki/{md_file[:-3]}">wiki</a></p>
</article>
{toc}
</div>"""


def docs_hub() -> str:
    groups = {}
    for _, p, t, d, g in GUIDE:
        groups.setdefault(g, []).append(f'<a class="doc-card" href="{p}"><h3>{esc(t)}</h3><p>{esc(d)}</p></a>')
    sections = "".join(f'<section><h2>{g}</h2><div class="doc-cards">{"".join(c)}</div></section>' for g, c in groups.items())
    return f"""<div class="doc-layout">
<aside class="side"><nav aria-label="Guide">{side_nav("docs.html")}</nav></aside>
<article class="doc wide"><h1>Documentation</h1>
<p class="lede">Everything about RB-Term. The same pages are in the <a href="https://github.com/{REPO}/wiki">GitHub wiki</a>.
Press <kbd>/</kbd> to search.</p>
{sections}
</article>
<span></span>
</div>"""


def search_index() -> list:
    out = []
    for md_file, page_name, title, _, _ in GUIDE:
        body = render_markdown((ROOT / "wiki" / md_file).read_text(encoding="utf-8"))
        anchor, heading = "", title
        for part in re.split(r'(<h[23] id="[^"]+">.*?</h[23]>)', body):
            m = re.match(r'<h[23] id="([^"]+)">(.*?)</h[23]>', part)
            if m:
                anchor, heading = m.group(1), html.unescape(re.sub("<[^>]+>", "", m.group(2)))
                continue
            text = html.unescape(re.sub(r"\s+", " ", re.sub("<[^>]+>", " ", part))).strip()
            if text or anchor:
                out.append({"p": page_name, "a": anchor, "t": title, "h": heading, "x": text[:1500]})
    return out



TERM_CSS = """
.brand { display: inline-flex; align-items: center; gap: 0.5rem; }
.brand-plane { display: block; }
.gallery { display: grid; grid-template-columns: repeat(auto-fill, minmax(320px, 1fr)); gap: 1rem; margin: 1rem 0 1.5rem; }
.gallery figure { margin: 0; }
.gallery img, .hero-code img { width: 100%; height: auto; border-radius: 12px; border: 1px solid var(--border); display: block; }
.gallery figcaption { color: var(--dim); font-size: 0.92rem; margin-top: 0.4rem; }
"""


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--release")
    ap.add_argument("--shots")
    ap.add_argument("--out", default="_site")
    args = ap.parse_args()
    rel = None
    if args.release:
        try:
            rel = json.loads(Path(args.release).read_text(encoding="utf-8"))
        except (OSError, ValueError):
            rel = None

    out = Path(args.out)
    if out.exists():
        shutil.rmtree(out)
    shutil.copytree(ROOT / "site" / "static", out)
    (out / "term.css").write_text(TERM_CSS, encoding="utf-8")
    (out / "CNAME").write_text("term.etworks.xyz\n", encoding="utf-8")
    (out / ".nojekyll").write_text("", encoding="utf-8")
    shutil.copy(ROOT / "data/rb-term.svg", out / "rb-term.svg")

    shots = set()
    if args.shots and Path(args.shots).is_dir():
        from PIL import Image
        (out / "shots").mkdir()
        for name in ("rb-term-rose", "rb-term-dawn"):
            f = Path(args.shots) / f"{name}.png"
            if f.exists():
                Image.open(f).convert("RGB").save(out / "shots" / f.name)
                shots.add(name)
        if "rb-term-rose" in shots:
            img = Image.open(out / "shots/rb-term-rose.png")
            canvas = Image.new("RGB", (1200, 630), (0x16, 0x0c, 0x12))
            img.thumbnail((1120, 590))
            canvas.paste(img, ((1200 - img.width) // 2, (630 - img.height) // 2))
            canvas.save(out / "og.jpg", quality=86)
    if not (out / "og.jpg").exists():
        from PIL import Image
        logo = Image.open(ROOT / "data/rb-term-256.png").convert("RGBA")
        canvas = Image.new("RGB", (1200, 630), (0x16, 0x0c, 0x12))
        canvas.paste(logo, ((1200 - logo.width) // 2, (630 - logo.height) // 2), logo)
        canvas.save(out / "og.jpg", quality=86)

    (out / "index.html").write_text(page("Home", home(rel, shots), "index.html",
        "RB-Term: a terminal for Linux, Windows, macOS and the RBI Kernel, in E_DX Rose. Tabs, splits, a drop-down terminal, "
        "glass, and profiles for your shell, RBIScript and the RBI Kernel.", jsonld(rel)), encoding="utf-8")
    for md_file, page_name, title, desc, _ in GUIDE:
        (out / page_name).write_text(page(title, guide_page(md_file, page_name), page_name, desc), encoding="utf-8")
    (out / "docs.html").write_text(page("Documentation", docs_hub(), "docs.html",
        "All RB-Term documentation: install, profiles, the RBI Kernel, shortcuts, settings and building."), encoding="utf-8")
    (out / "search.json").write_text(json.dumps(search_index(), ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
    (out / "404.html").write_text(page("Not found", """<section class="hero small-hero"><div class="hero-text">
<h1>Nothing here.</h1><p class="lede">That page doesn't exist (or moved). <a href="index.html">Back home</a>.</p></div></section>""",
        "404.html", "Page not found.", robots="noindex"), encoding="utf-8")
    pages = ["", *[p for _, p, _, _, _ in GUIDE], "docs.html"]
    (out / "sitemap.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n'
        + "".join(f"  <url><loc>{SITE_URL}{p}</loc></url>\n" for p in pages) + "</urlset>\n", encoding="utf-8")
    (out / "robots.txt").write_text(f"User-agent: *\nAllow: /\nSitemap: {SITE_URL}sitemap.xml\n", encoding="utf-8")
    print(f"Built {len(pages)} pages into {out}/")


if __name__ == "__main__":
    main()
