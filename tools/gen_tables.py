#!/usr/bin/env python3
"""
Deterministic static table generator for Hypertext (WHATWG HTML Living Standard engine).

Generates:
  - src/atoms_defs.hydro    : Hydro constants for namespaces, node kinds, quirks, static atoms.
  - hypertext/tables.asm    : Freestanding 0-byte-on-import Sapphire assembly module providing:
      * Compact suffix-merged DAWG for all 2,231 WHATWG named character references
      * Windows-1252 C1 replacement table (WHATWG §13.2.5.80)
      * Static tag/attribute atom hash table & canonical strings
      * SVG / MathML case-adjustment tables (WHATWG §13.2.6.5)
      * Foreign attribute namespace & local-name resolution
      * WHATWG §13.2.6.4.1 quirks / limited-quirks DOCTYPE public identifier matcher
"""

import html.entities
import os
import re
import sys
from collections import deque

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import encoding_meta
import single_byte_tables

# ----------------------------------------------------------------------------
# Constants
# ----------------------------------------------------------------------------
NS_HTML = 0
NS_SVG = 1
NS_MATHML = 2
NS_XLINK = 3
NS_XML = 4
NS_XMLNS = 5

QUIRKS_NONE = 0
QUIRKS_FULL = 1
QUIRKS_LIMITED = 2

NODE_DOCUMENT = 1
NODE_ELEMENT = 2
NODE_TEXT = 3
NODE_COMMENT = 4
NODE_DOCTYPE = 5
NODE_DOCFRAG = 6
NODE_PROCESSING_INSTRUCTION = 7

# ----------------------------------------------------------------------------
# Pre-Seeded Static Atoms (Tags + Attributes)
# ----------------------------------------------------------------------------
HTML_TAGS = [
    "a", "abbr", "acronym", "address", "applet", "area", "article", "aside",
    "audio", "b", "base", "basefont", "bdi", "bdo", "bgsound", "big", "blink",
    "blockquote", "body", "br", "button", "canvas", "caption", "center", "cite",
    "code", "col", "colgroup", "command", "data", "datalist", "dd", "del",
    "details", "dfn", "dialog", "dir", "div", "dl", "dt", "em", "embed",
    "fieldset", "figcaption", "figure", "font", "footer", "form", "frame",
    "frameset", "h1", "h2", "h3", "h4", "h5", "h6", "head", "header", "hgroup",
    "hr", "html", "i", "iframe", "image", "img", "input", "ins", "isindex",
    "kbd", "keygen", "label", "legend", "li", "link", "listing", "main", "map",
    "mark", "marquee", "math", "menu", "menuitem", "meta", "meter", "multicol",
    "nav", "nextid", "nobr", "noembed", "noframes", "noscript", "object", "ol",
    "optgroup", "option", "output", "p", "param", "picture", "plaintext", "pre",
    "progress", "q", "rb", "rp", "rt", "rtc", "ruby", "s", "samp", "script",
    "search", "section", "select", "slot", "small", "source", "spacer", "span",
    "strike", "strong", "style", "sub", "summary", "sup", "svg", "table",
    "tbody", "td", "template", "textarea", "tfoot", "th", "thead", "time",
    "title", "tr", "track", "tt", "u", "ul", "var", "video", "wbr", "xmp",
]

SVG_TAG_ADJUSTMENTS = {
    "altglyph": "altGlyph",
    "altglyphdef": "altGlyphDef",
    "altglyphitem": "altGlyphItem",
    "animatecolor": "animateColor",
    "animatemotion": "animateMotion",
    "animatetransform": "animateTransform",
    "clippath": "clipPath",
    "feblend": "feBlend",
    "fecolormatrix": "feColorMatrix",
    "fecomponenttransfer": "feComponentTransfer",
    "fecomposite": "feComposite",
    "feconvolvematrix": "feConvolveMatrix",
    "fediffuselighting": "feDiffuseLighting",
    "fedisplacementmap": "feDisplacementMap",
    "fedistantlight": "feDistantLight",
    "fedropshadow": "feDropShadow",
    "feflood": "feFlood",
    "fefunca": "feFuncA",
    "fefuncb": "feFuncB",
    "fefuncg": "feFuncG",
    "fefuncr": "feFuncR",
    "fegaussianblur": "feGaussianBlur",
    "feimage": "feImage",
    "femerge": "feMerge",
    "femergenode": "feMergeNode",
    "femorphology": "feMorphology",
    "feoffset": "feOffset",
    "fepointlight": "fePointLight",
    "fespecularlighting": "feSpecularLighting",
    "fespotlight": "feSpotLight",
    "fetile": "feTile",
    "feturbulence": "feTurbulence",
    "foreignobject": "foreignObject",
    "glyphref": "glyphRef",
    "lineargradient": "linearGradient",
    "radialgradient": "radialGradient",
    "textpath": "textPath",
}

SVG_EXTRA_TAGS = [
    "circle", "defs", "desc", "ellipse", "filter", "g", "line", "marker",
    "mask", "metadata", "path", "pattern", "polygon", "polyline", "rect",
    "stop", "switch", "symbol", "text", "tspan", "use",
]

MATHML_TAGS = [
    "annotation-xml", "annotation", "menclose", "merror", "mfenced", "mfrac",
    "mglyph", "mi", "mmultiscripts", "mn", "mo", "mover", "mpadded", "mphantom",
    "mroot", "mrow", "ms", "mspace", "msqrt", "mstyle", "msub", "msubsup",
    "msup", "mtable", "mtd", "mtext", "mtr", "munder", "munderover", "semantics",
    "malignmark",
]

COMMON_ATTRS = [
    "abbr", "accept", "accept-charset", "accesskey", "action", "align", "alink",
    "allow", "allowfullscreen", "alt", "archive", "as", "async",
    "autocapitalize", "autocomplete", "autofocus", "autoplay", "axis",
    "background", "bgcolor", "blocking", "border", "capture", "cellpadding",
    "cellspacing", "challenge", "charset", "checked", "cite", "class",
    "classid", "clear", "codebase", "codetype", "color", "cols", "colspan",
    "command", "content", "contenteditable", "contextmenu", "controls",
    "coords", "crossorigin", "data", "datetime", "decoding", "default", "defer",
    "dir", "direction", "dirname", "disabled", "download", "draggable",
    "enctype", "enterkeyhint", "face", "for", "form", "formaction",
    "formenctype", "formmethod", "formnovalidate", "formtarget", "frame",
    "headers", "height", "hidden", "high", "href", "hreflang", "hspace",
    "http-equiv", "icon", "id", "imagesizes", "imagesrcset", "inert",
    "inputmode", "integrity", "is", "ismap", "itemid", "itemprop", "itemref",
    "itemscope", "itemtype", "kind", "label", "lang", "language", "link",
    "list", "loading", "longdesc", "loop", "low", "manifest", "marginheight",
    "marginwidth", "max", "maxlength", "media", "method", "min", "minlength",
    "multiple", "muted", "name", "nomodule", "nonce", "noshade", "novalidate",
    "open", "optimum", "pattern", "ping", "placeholder", "playsinline",
    "popover", "popovertarget", "popovertargetaction", "poster", "preload",
    "profile", "prompt", "radiogroup", "readonly", "referrerpolicy", "rel",
    "required", "rev", "reversed", "role", "rows", "rowspan", "rules",
    "sandbox", "scheme", "scope", "scoped", "scrolling", "select", "selected",
    "shadowrootclonable", "shadowrootcustom " if False else "shadowrootdelegatesfocus",
    "shadowrootmode", "shape", "size", "sizes", "slot", "span", "spellcheck",
    "src", "srcdoc", "srclang", "srcset", "standby", "start", "step", "style",
    "summary", "tabindex", "target", "text", "title", "translate", "type",
    "usemap", "valign", "value", "valuetype", "version", "vlink", "vspace",
    "width", "wrap", "writingsuggestions", "xmlns", "xmlns:xlink",
    "xlink:actuate", "xlink:arcrole", "xlink:href", "xlink:role", "xlink:show",
    "xlink:title", "xlink:type", "xml:lang", "xml:space", "definitionurl",
]

# Remove accidental placeholder if any
COMMON_ATTRS = [a.strip() for a in COMMON_ATTRS if a.strip() and " if " not in a]
COMMON_ATTRS.append("shadowrootclonable")
COMMON_ATTRS.append("encoding")

SVG_ATTR_ADJUSTMENTS = {
    "attributename": "attributeName",
    "attributetype": "attributeType",
    "basefrequency": "baseFrequency",
    "baseprofile": "baseProfile",
    "calcmode": "calcMode",
    "clippathunits": "clipPathUnits",
    "diffuseconstant": "diffuseConstant",
    "edgemode": "edgeMode",
    "filterunits": "filterUnits",
    "glyphref": "glyphRef",
    "gradienttransform": "gradientTransform",
    "gradientunits": "gradientUnits",
    "kernelmatrix": "kernelMatrix",
    "kernelunitlength": "kernelUnitLength",
    "keypoints": "keyPoints",
    "keysplines": "keySplines",
    "keytimes": "keyTimes",
    "lengthadjust": "lengthAdjust",
    "limitingconeangle": "limitingConeAngle",
    "markerheight": "markerHeight",
    "markerunits": "markerUnits",
    "markerwidth": "markerWidth",
    "maskcontentunits": "maskContentUnits",
    "maskunits": "maskUnits",
    "numoctaves": "numOctaves",
    "pathlength": "pathLength",
    "patterncontentunits": "patternContentUnits",
    "patterntransform": "patternTransform",
    "patternunits": "patternUnits",
    "pointsatx": "pointsAtX",
    "pointsaty": "pointsAtY",
    "pointsatz": "pointsAtZ",
    "preservealpha": "preserveAlpha",
    "preserveaspectratio": "preserveAspectRatio",
    "primitiveunits": "primitiveUnits",
    "refx": "refX",
    "refy": "refY",
    "repeatcount": "repeatCount",
    "repeatdur": "repeatDur",
    "requiredextensions": "requiredExtensions",
    "requiredfeatures": "requiredFeatures",
    "specularconstant": "specularConstant",
    "specularexponent": "specularExponent",
    "spreadmethod": "spreadMethod",
    "startoffset": "startOffset",
    "stddeviation": "stdDeviation",
    "stitchtiles": "stitchTiles",
    "surfacescale": "surfaceScale",
    "systemlanguage": "systemLanguage",
    "tablevalues": "tableValues",
    "targetx": "targetX",
    "targety": "targetY",
    "textlength": "textLength",
    "viewbox": "viewBox",
    "viewtarget": "viewTarget",
    "xchannelselector": "xChannelSelector",
    "ychannelselector": "yChannelSelector",
    "zoomandpan": "zoomAndPan",
}

FOREIGN_ATTRS = {
    "xlink:actuate": (NS_XLINK, "actuate"),
    "xlink:arcrole": (NS_XLINK, "arcrole"),
    "xlink:href": (NS_XLINK, "href"),
    "xlink:role": (NS_XLINK, "role"),
    "xlink:show": (NS_XLINK, "show"),
    "xlink:title": (NS_XLINK, "title"),
    "xlink:type": (NS_XLINK, "type"),
    "xml:lang": (NS_XML, "lang"),
    "xml:space": (NS_XML, "space"),
    "xmlns": (NS_XMLNS, "xmlns"),
    "xmlns:xlink": (NS_XMLNS, "xlink"),
}

# ----------------------------------------------------------------------------
# Static Atom Metadata Bitmask Flags (u16 per static atom, index 0 = 0)
# ----------------------------------------------------------------------------
AF_HTML_SPECIAL     = 1 << 0
AF_DEFAULT_SCOPE    = 1 << 1
AF_IMPLIED_END      = 1 << 2
AF_ALL_IMPLIED_END  = 1 << 3
AF_VOID             = 1 << 4
AF_RAW_PARENT       = 1 << 5
AF_FORMATTING       = 1 << 6
AF_FOREIGN_BREAKOUT = 1 << 7
AF_HEADING          = 1 << 8
AF_BODY_BLOCK       = 1 << 9
AF_MATHML_SPECIAL   = 1 << 10
AF_MATHML_TEXT_IP   = 1 << 11
AF_IN_BODY_PLAIN    = 1 << 12

ATOM_FLAG_DEFS = [
    ("AF_HTML_SPECIAL", AF_HTML_SPECIAL),
    ("AF_DEFAULT_SCOPE", AF_DEFAULT_SCOPE),
    ("AF_IMPLIED_END", AF_IMPLIED_END),
    ("AF_ALL_IMPLIED_END", AF_ALL_IMPLIED_END),
    ("AF_VOID", AF_VOID),
    ("AF_RAW_PARENT", AF_RAW_PARENT),
    ("AF_FORMATTING", AF_FORMATTING),
    ("AF_FOREIGN_BREAKOUT", AF_FOREIGN_BREAKOUT),
    ("AF_HEADING", AF_HEADING),
    ("AF_BODY_BLOCK", AF_BODY_BLOCK),
    ("AF_MATHML_SPECIAL", AF_MATHML_SPECIAL),
    ("AF_MATHML_TEXT_IP", AF_MATHML_TEXT_IP),
    ("AF_IN_BODY_PLAIN", AF_IN_BODY_PLAIN),
]

# Exact match with _is_special (NS_HTML) in src/tree.hydro
SET_HTML_SPECIAL = {
    "address", "applet", "area", "article", "aside", "base", "basefont",
    "bgsound", "blockquote", "body", "br", "button", "caption", "center",
    "col", "colgroup", "dd", "details", "dir", "div", "dl", "dt", "embed",
    "fieldset", "figcaption", "figure", "footer", "form", "frame", "frameset",
    "h1", "h2", "h3", "h4", "h5", "h6", "head", "header", "hgroup", "hr",
    "html", "iframe", "img", "input", "keygen", "li", "link", "listing",
    "main", "marquee", "menu", "meta", "nav", "noembed", "noframes",
    "noscript", "object", "ol", "p", "param", "plaintext", "pre", "script",
    "search", "section", "select", "source", "style", "summary", "table",
    "tbody", "td", "template", "textarea", "tfoot", "th", "thead", "title",
    "tr", "track", "ul", "wbr", "xmp",
}

# Exact match with _is_default_scope_boundary (NS_HTML) in src/tree.hydro
SET_DEFAULT_SCOPE = {
    "applet", "caption", "html", "table", "td", "th", "marquee", "object",
    "select", "template",
}

# Exact match with _is_implied_end_tag in src/tree.hydro
SET_IMPLIED_END = {
    "dd", "dt", "li", "optgroup", "option", "p", "rb", "rp", "rt", "rtc",
}

# Exact match with _gen_all_implied_end_tags in src/tree.hydro
SET_ALL_IMPLIED_END = SET_IMPLIED_END | {
    "caption", "colgroup", "tbody", "td", "tfoot", "th", "thead", "tr",
}

# Exact match with _is_void in src/serialize.hydro
SET_VOID = {
    "area", "base", "basefont", "bgsound", "br", "col", "embed", "frame",
    "hr", "img", "input", "keygen", "link", "meta", "param", "source",
    "track", "wbr",
}

# Exact match with _is_raw_parent (unconditional) in src/serialize.hydro
SET_RAW_PARENT = {
    "style", "script", "xmp", "iframe", "noembed", "noframes", "plaintext",
}

SET_FORMATTING = {
    "a", "b", "big", "code", "em", "font", "i", "nobr", "s", "small",
    "strike", "strong", "tt", "u",
}

# Exact match with _is_foreign_breakout (unconditional) in src/tree.hydro
SET_FOREIGN_BREAKOUT = {
    "b", "big", "blockquote", "body", "br", "center", "code", "dd", "div",
    "dl", "dt", "em", "embed", "h1", "h2", "h3", "h4", "h5", "h6", "head",
    "hr", "i", "img", "li", "listing", "menu", "meta", "nobr", "ol", "p",
    "pre", "ruby", "s", "small", "span", "strong", "strike", "sub", "sup",
    "table", "tt", "u", "ul", "var",
}

SET_HEADING = {"h1", "h2", "h3", "h4", "h5", "h6"}

# Exact match with block start tags in _mode_in_body in src/tree.hydro
SET_BODY_BLOCK = {
    "address", "article", "aside", "blockquote", "center", "details",
    "dialog", "dir", "div", "dl", "fieldset", "figcaption", "figure",
    "footer", "header", "hgroup", "main", "menu", "nav", "ol", "p",
    "search", "section", "summary", "ul",
}

SET_MATHML_SPECIAL = {"mi", "mo", "mn", "ms", "mtext", "annotation-xml"}
SET_MATHML_TEXT_IP = {"mi", "mo", "mn", "ms", "mtext"}

# Every HTML start tag with a dedicated branch in _mode_in_body (src/tree.hydro)
SET_IN_BODY_SPECIAL_START = (
    {"html", "body", "frameset"}
    | {"base", "basefont", "bgsound", "link", "meta", "noframes", "script", "style", "template", "title"}
    | SET_BODY_BLOCK
    | SET_HEADING
    | {"pre", "listing", "form", "li", "dd", "dt", "plaintext", "button"}
    | {"applet", "marquee", "object", "table"}
    | {"area", "br", "embed", "img", "keygen", "wbr"}
    | {"input", "param", "source", "track", "hr", "image", "textarea", "xmp", "iframe"}
    | {"noembed", "noscript", "select", "option", "optgroup", "rb", "rtc", "rp", "rt"}
    | {"math", "svg"}
    | {"caption", "col", "colgroup", "frame", "head", "tbody", "td", "tfoot", "th", "thead", "tr"}
    | SET_FORMATTING
)

SET_IN_BODY_PLAIN = set(HTML_TAGS) - SET_IN_BODY_SPECIAL_START

WIN1252_C1 = [
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
]

# ----------------------------------------------------------------------------
# WHATWG §13.2.6.4.1 Quirks / Limited-Quirks DOCTYPE tables (ASCII lowercase)
# ----------------------------------------------------------------------------
QUIRKS_EXACT = [
    "-//w3o//dtd w3 html strict 3.0//en//",
    "-/w3c/dtd html 4.0 transitional/en",
    "html",
]

QUIRKS_PREFIX = [
    "+//silmaril//dtd html pro v0r11 19970101//",
    "-//as//dtd html 3.0 aswedit + extensions//",
    "-//advasoft ltd//dtd html 3.0 aswedit + extensions//",
    "-//ietf//dtd html 2.0 level 1//",
    "-//ietf//dtd html 2.0 level 2//",
    "-//ietf//dtd html 2.0 strict level 1//",
    "-//ietf//dtd html 2.0 strict level 2//",
    "-//ietf//dtd html 2.0 strict//",
    "-//ietf//dtd html 2.0//",
    "-//ietf//dtd html 2.1e//",
    "-//ietf//dtd html 3.0//",
    "-//ietf//dtd html 3.2 final//",
    "-//ietf//dtd html 3.2//",
    "-//ietf//dtd html 3//",
    "-//ietf//dtd html level 0//",
    "-//ietf//dtd html level 1//",
    "-//ietf//dtd html level 2//",
    "-//ietf//dtd html level 3//",
    "-//ietf//dtd html strict level 0//",
    "-//ietf//dtd html strict level 1//",
    "-//ietf//dtd html strict level 2//",
    "-//ietf//dtd html strict level 3//",
    "-//ietf//dtd html strict//",
    "-//ietf//dtd html//",
    "-//metrius//dtd metrius presentational//",
    "-//microsoft//dtd internet explorer 2.0 html strict//",
    "-//microsoft//dtd internet explorer 2.0 html//",
    "-//microsoft//dtd internet explorer 2.0 tables//",
    "-//microsoft//dtd internet explorer 3.0 html strict//",
    "-//microsoft//dtd internet explorer 3.0 html//",
    "-//microsoft//dtd internet explorer 3.0 tables//",
    "-//netscape comm. corp.//dtd html//",
    "-//netscape comm. corp.//dtd strict html//",
    "-//o'reilly and associates//dtd html 2.0//",
    "-//o'reilly and associates//dtd html extended 1.0//",
    "-//o'reilly and associates//dtd html extended relaxed 1.0//",
    "-//sq//dtd html 2.0 hotmetal + extensions//",
    "-//softquad software//dtd hotmetal pro 6.0::19990601::extensions to html 4.0//",
    "-//softquad//dtd hotmetal pro 4.0::19971010::extensions to html 4.0//",
    "-//spyglass//dtd html 2.0 extended//",
    "-//sun microsystems corp.//dtd hotjava html//",
    "-//sun microsystems corp.//dtd hotjava strict html//",
    "-//w3c//dtd html 3 1995-03-24//",
    "-//w3c//dtd html 3.2 draft//",
    "-//w3c//dtd html 3.2 final//",
    "-//w3c//dtd html 3.2//",
    "-//w3c//dtd html 3.2s draft//",
    "-//w3c//dtd html 4.0 frameset//",
    "-//w3c//dtd html 4.0 transitional//",
    "-//w3c//dtd html experimental 19960712//",
    "-//w3c//dtd html experimental 970421//",
    "-//w3c//dtd w3 html//",
    "-//w3o//dtd w3 html 3.0//",
    "-//webtechs//dtd mozilla html 2.0//",
    "-//webtechs//dtd mozilla html//",
]

QUIRKS_PREFIX_NO_SYS = [
    "-//w3c//dtd html 4.01 frameset//",
    "-//w3c//dtd html 4.01 transitional//",
]

LIMITED_PREFIX = [
    "-//w3c//dtd xhtml 1.0 frameset//",
    "-//w3c//dtd xhtml 1.0 transitional//",
]

LIMITED_PREFIX_HAS_SYS = [
    "-//w3c//dtd html 4.01 frameset//",
    "-//w3c//dtd html 4.01 transitional//",
]

# ----------------------------------------------------------------------------
# Atom Table Construction
# ----------------------------------------------------------------------------
def build_atoms():
    ordered = []

    def add(name):
        assert name == name.lower() or name in ("",), f"Atom must be lowercase: {name}"
        if name not in ordered:
            ordered.append(name)

    for t in HTML_TAGS:
        add(t)
    for t in sorted(SVG_TAG_ADJUSTMENTS.keys()):
        add(t)
    for t in SVG_EXTRA_TAGS:
        add(t)
    for t in MATHML_TAGS:
        add(t)
    for a in COMMON_ATTRS:
        add(a)
    for a in sorted(SVG_ATTR_ADJUSTMENTS.keys()):
        add(a)
    add("selectedcontent")
    add("shadowrootmode")
    add("shadowrootdelegatesfocus")
    add("shadowrootclonable")
    add("shadowrootserializable")
    add("shadowrootslotassignment")

    # Assign IDs 1..N
    atom_map = {}
    for i, s in enumerate(ordered, start=1):
        atom_map[s] = i
    return ordered, atom_map


def build_atom_flags(ordered, atom_map):
    flags = [0] * (len(ordered) + 1)
    flag_sets = [
        (AF_HTML_SPECIAL, SET_HTML_SPECIAL),
        (AF_DEFAULT_SCOPE, SET_DEFAULT_SCOPE),
        (AF_IMPLIED_END, SET_IMPLIED_END),
        (AF_ALL_IMPLIED_END, SET_ALL_IMPLIED_END),
        (AF_VOID, SET_VOID),
        (AF_RAW_PARENT, SET_RAW_PARENT),
        (AF_FORMATTING, SET_FORMATTING),
        (AF_FOREIGN_BREAKOUT, SET_FOREIGN_BREAKOUT),
        (AF_HEADING, SET_HEADING),
        (AF_BODY_BLOCK, SET_BODY_BLOCK),
        (AF_MATHML_SPECIAL, SET_MATHML_SPECIAL),
        (AF_MATHML_TEXT_IP, SET_MATHML_TEXT_IP),
        (AF_IN_BODY_PLAIN, SET_IN_BODY_PLAIN),
    ]
    assert SET_IN_BODY_PLAIN.isdisjoint(SET_IN_BODY_SPECIAL_START)
    for bit, names in flag_sets:
        for name in names:
            assert name in atom_map, f"Missing atom for flag 0x{bit:04X}: {name}"
            flags[atom_map[name]] |= bit
    return flags


def hydro_const_name(s):
    return "ATOM_" + re.sub(r"[^A-Za-z0-9]+", "_", s).upper()


def fnv1a32(data: bytes) -> int:
    h = 0x811C9DC5
    for b in data:
        h ^= b
        h = (h * 0x01000193) & 0xFFFFFFFF
    return h


# ----------------------------------------------------------------------------
# Minimized Radix-DAWG for WHATWG Named Character References
# ----------------------------------------------------------------------------
def build_entity_dawg():
    """
    Build a minimized radix-DAWG (Patricia trie with suffix merging) for all
    2,231 named character references in html.entities.html5.

    State encoding (u32, opaque to callers; 0 = fresh at root):
      - Low 16 bits == 0: at node boundary, node_id = state >> 16 (0 means root=1)
      - Low 16 bits != 0: inside radix edge e = (state & 0xFFFF) - 1 at byte offset
        pos = state >> 16 (1 <= pos < label_len)

    Returns CSR buffers indexed 1..num_states:
      node_edge_start[s-1] .. node_edge_start[s] -> outgoing edges of state s
    """
    entity_map = {k: v.encode("utf-8") for k, v in html.entities.html5.items()}

    # Phase 1: build byte trie
    trie_children = [{}]
    trie_term = [None]
    for name, payload in entity_map.items():
        cur = 0
        for ch in name:
            c = ord(ch)
            nxt = trie_children[cur].get(c)
            if nxt is None:
                nxt = len(trie_children)
                trie_children[cur][c] = nxt
                trie_children.append({})
                trie_term.append(None)
            cur = nxt
        trie_term[cur] = payload

    # Phase 2: radix-compress single-child non-terminal chains
    rchildren = [[]]
    rterm = [None]
    old_to_new = {0: 0}
    q = deque([0])
    while q:
        u = q.popleft()
        nu = old_to_new[u]
        rterm[nu] = trie_term[u]
        for c, v in sorted(trie_children[u].items()):
            label = bytearray([c])
            while len(trie_children[v]) == 1 and trie_term[v] is None:
                (c2, v2), = trie_children[v].items()
                label.append(c2)
                v = v2
            nv = len(rchildren)
            rchildren.append([])
            rterm.append(None)
            old_to_new[v] = nv
            q.append(v)
            rchildren[nu].append((bytes(label), nv))

    # Phase 3: bottom-up minimization (merge identical subtrees)
    order = []
    seen = {0}
    q = deque([0])
    while q:
        u = q.popleft()
        order.append(u)
        for _label, v in rchildren[u]:
            if v not in seen:
                seen.add(v)
                q.append(v)

    canon = {}
    mstate = [0] * len(rchildren)
    min_nodes = {}  # state_id -> (payload_or_None, [(label_bytes, child_state)])
    next_id = 0
    for u in reversed(order):
        et = tuple((lbl, mstate[v]) for lbl, v in rchildren[u])
        sig = (rterm[u], et)
        if sig in canon:
            mstate[u] = canon[sig]
        else:
            next_id += 1
            canon[sig] = next_id
            mstate[u] = next_id
            min_nodes[next_id] = (rterm[u], et)

    root_state = mstate[0]
    num_states = next_id
    assert num_states < 4096, f"radix-DAWG states {num_states} exceeds 12-bit limit"

    # Remap root_state -> 1
    def remap(s):
        if s == root_state:
            return 1
        if s == 1:
            return root_state
        return s

    final_nodes = [None] * (num_states + 1)
    for sid in range(1, num_states + 1):
        payload, et = min_nodes[sid]
        final_nodes[remap(sid)] = (
            payload,
            [(lbl, remap(child)) for lbl, child in et],
        )

    # Unique payloads
    payload_to_idx = {}
    payload_list = []
    for sid in range(1, num_states + 1):
        payload, _et = final_nodes[sid]
        if payload is not None and payload not in payload_to_idx:
            payload_to_idx[payload] = len(payload_list)
            payload_list.append(payload)
    assert len(payload_list) < 65535

    node_payload = [0xFFFF] * (num_states + 1)
    node_edge_start = []
    edge_child = []
    edge_label_end = []
    label_data = bytearray()

    for sid in range(1, num_states + 1):
        payload, et = final_nodes[sid]
        node_edge_start.append(len(edge_child))
        if payload is not None:
            node_payload[sid] = payload_to_idx[payload]
        for lbl, child in et:
            assert 1 <= len(lbl) <= 63
            label_data.extend(lbl)
            edge_child.append(child)
            edge_label_end.append(len(label_data))
            assert len(edge_child) < 65535
            assert len(label_data) < 65535
    node_edge_start.append(len(edge_child))

    return {
        "num_states": num_states,
        "root_state": 1,
        "node_payload": node_payload,
        "node_edge_start": node_edge_start,
        "edge_child": edge_child,
        "edge_label_end": edge_label_end,
        "label_data": bytes(label_data),
        "payload_list": payload_list,
    }


def _sim_entity_step(dawg, state, byte):
    """Exact bit-accurate simulation of hypertext/tables.asm entity_step."""
    edge_start = dawg["node_edge_start"]
    edge_child = dawg["edge_child"]
    edge_label_end = dawg["edge_label_end"]
    label_data = dawg["label_data"]
    node_payload = dawg["node_payload"]

    low = state & 0xFFFF
    if low != 0:
        # Inside edge
        e = low - 1
        pos = state >> 16
        ls = 0 if e == 0 else edge_label_end[e - 1]
        le = edge_label_end[e]
        if pos >= le - ls:
            return 0, 0
        if label_data[ls + pos] != byte:
            return 0, 0
        pos += 1
        if pos < le - ls:
            return (pos << 16) | (e + 1), 0
        nst = edge_child[e]
        info = 0
        pl = node_payload[nst]
        if pl != 0xFFFF:
            info = pl | 0x80000000
            if byte == 59:
                info |= 0x40000000
        return nst << 16, info
    else:
        st = state >> 16
        if st == 0:
            st = 1
        if st >= len(edge_start):
            return 0, 0
        e = edge_start[st - 1]
        hi = edge_start[st]
        while e < hi:
            ls = 0 if e == 0 else edge_label_end[e - 1]
            le = edge_label_end[e]
            llen = le - ls
            if label_data[ls] == byte:
                if llen == 1:
                    nst = edge_child[e]
                    info = 0
                    pl = node_payload[nst]
                    if pl != 0xFFFF:
                        info = pl | 0x80000000
                        if byte == 59:
                            info |= 0x40000000
                    return nst << 16, info
                else:
                    return (1 << 16) | (e + 1), 0
            e += 1
        return 0, 0


def verify_dawg(dawg):
    """Exhaustively verify radix-DAWG matches all 2,231 WHATWG entities exactly."""
    entity_map = {k: v.encode("utf-8") for k, v in html.entities.html5.items()}
    payload_list = dawg["payload_list"]

    for name, expected in entity_map.items():
        state = 0
        best = None
        best_len = 0
        best_semi = False
        consumed = 0
        for ch in name:
            b = ord(ch)
            nst, info = _sim_entity_step(dawg, state, b)
            assert nst != 0, f"Failed transition for {name!r} at pos {consumed} byte {b}"
            state = nst
            consumed += 1
            if info & 0x80000000:
                best = payload_list[info & 0xFFFF]
                best_len = consumed
                best_semi = bool(info & 0x40000000)
        assert best == expected and best_len == len(name), (
            f"Payload mismatch for {name!r}: got {best!r} len {best_len}, expected {expected!r}"
        )
        assert best_semi == name.endswith(";"), f"semicolon flag mismatch on {name!r}"

    def longest_match(s):
        state = 0
        best = None
        best_len = 0
        best_semi = False
        consumed = 0
        for ch in s:
            b = ord(ch)
            nst, info = _sim_entity_step(dawg, state, b)
            if nst == 0:
                break
            state = nst
            consumed += 1
            if info & 0x80000000:
                best = payload_list[info & 0xFFFF]
                best_len = consumed
                best_semi = bool(info & 0x40000000)
        return best, best_len, best_semi

    assert longest_match("notit;") == (entity_map["not"], 3, False)
    assert longest_match("notin;") == (entity_map["notin;"], 6, True)
    assert longest_match("not;") == (entity_map["not;"], 4, True)
    assert longest_match("CounterClockwiseContourIntegral;") == (
        entity_map["CounterClockwiseContourIntegral;"], 32, True
    )
    assert longest_match("NotEqualTilde;") == (entity_map["NotEqualTilde;"], 14, True)
    assert longest_match("xyz") == (None, 0, False)
    # Mid-edge mismatch rollback: 'noti' matches 'not'; 'notix' mismatches at x
    assert longest_match("notix") == (entity_map["not"], 3, False)


# ----------------------------------------------------------------------------
# Assembly Helpers
# ----------------------------------------------------------------------------
def fmt_bytes(data: bytes, per_line=16):
    lines = []
    for i in range(0, len(data), per_line):
        chunk = data[i:i + per_line]
        lines.append("\tbyte " + ", ".join(f"0x{b:02X}" for b in chunk))
    return lines


def fmt_u16(vals, per_line=12):
    lines = []
    for i in range(0, len(vals), per_line):
        chunk = vals[i:i + per_line]
        lines.append("\tword " + ", ".join(f"0x{v:04X}" for v in chunk))
    return lines


def fmt_u32(vals, per_line=8):
    lines = []
    for i in range(0, len(vals), per_line):
        chunk = vals[i:i + per_line]
        lines.append("\tdword " + ", ".join(f"0x{v:08X}" for v in chunk))
    return lines


def generate_hydro(ordered, atom_map):
    lines = []
    lines.append("// src/atoms_defs.hydro — Generated by tools/gen_tables.py (do not hand-edit)")
    lines.append("// Pre-seeded namespace, node kind, quirks mode, and static atom constants.")
    lines.append("")
    lines.append("module_version 1, 0, 0")
    lines.append("")
    lines.append("export const NS_HTML: u32 = 0")
    lines.append("export const NS_SVG: u32 = 1")
    lines.append("export const NS_MATHML: u32 = 2")
    lines.append("export const NS_XLINK: u32 = 3")
    lines.append("export const NS_XML: u32 = 4")
    lines.append("export const NS_XMLNS: u32 = 5")
    lines.append("")
    lines.append("export const QUIRKS_NONE: u32 = 0")
    lines.append("export const QUIRKS_FULL: u32 = 1")
    lines.append("export const QUIRKS_LIMITED: u32 = 2")
    lines.append("")
    lines.append("export const NODE_DOCUMENT: u32 = 1")
    lines.append("export const NODE_ELEMENT: u32 = 2")
    lines.append("export const NODE_TEXT: u32 = 3")
    lines.append("export const NODE_COMMENT: u32 = 4")
    lines.append("export const NODE_DOCTYPE: u32 = 5")
    lines.append("export const NODE_DOCFRAG: u32 = 6")
    lines.append("export const NODE_PROCESSING_INSTRUCTION: u32 = 7")
    lines.append("")
    lines.append(f"export const STATIC_ATOM_COUNT: u32 = {len(ordered)}")
    lines.append(f"export const FIRST_DYNAMIC_ATOM: u32 = {len(ordered) + 1}")
    lines.append("")
    for name, val in ATOM_FLAG_DEFS:
        lines.append(f"export const {name}: u32 = 0x{val:04X}")
    lines.append("")
    for i, s in enumerate(ordered, start=1):
        lines.append(f"export const {hydro_const_name(s)}: u32 = {i}")
    lines.append("")
    return "\n".join(lines)


def enc_const_name(name):
    special = {
        "UTF-8": "ENC_UTF8",
        "UTF-16LE": "ENC_UTF16LE",
        "UTF-16BE": "ENC_UTF16BE",
    }
    if name in special:
        return special[name]
    return "ENC_" + re.sub(r"[^A-Za-z0-9]+", "_", name).upper()


def generate_encoding_defs():
    lines = []
    lines.append("// src/encoding_defs.hydro — Generated by tools/gen_tables.py (do not hand-edit)")
    lines.append("// WHATWG Encoding Standard canonical encoding IDs.")
    lines.append("")
    lines.append("module_version 1, 0, 0")
    lines.append("")
    lines.append("export const ENC_NONE: u32 = 0")
    for idx, name in enumerate(encoding_meta.ENCODING_NAMES, start=1):
        cname = enc_const_name(name)
        lines.append(f"export const {cname}: u32 = {idx}")
    lines.append("export const ENC_SINGLE_BYTE_FIRST: u32 = 6")
    lines.append("export const ENC_SINGLE_BYTE_LAST: u32 = 33")
    lines.append("")
    return "\n".join(lines)


def generate_asm(ordered, atom_map, dawg):
    L = []
    A = L.append

    A("// hypertext/tables.asm — Generated static data & lookup helpers (tools/gen_tables.py)")
    A("// 0 bytes emitted on import (`region rodata, align=8` + `region text, align=16`).")
    A("// Contents:")
    A("//   - 2,231 WHATWG named character references minimized radix-DAWG")
    A("//   - Windows-1252 C1 replacement table (§13.2.5.80)")
    A("//   - Static tag/attribute atoms (hash table + canonical lowercase strings)")
    A("//   - SVG/MathML case-adjustment tables (§13.2.6.5)")
    A("//   - Foreign attribute namespaces (xlink/xml/xmlns)")
    A("//   - Quirks / Limited-Quirks DOCTYPE public identifier table (§13.2.6.4.1)")
    A("")
    A("module_version 1, 0, 0")
    A("")

    # Payload table offsets
    payload_offsets = []
    payload_bytes = bytearray()
    for p in dawg["payload_list"]:
        assert len(payload_bytes) < 65535
        payload_offsets.append(len(payload_bytes))
        payload_bytes.extend(p)

    # Atom string blob
    atom_offsets = [0]
    atom_bytes = bytearray()
    for s in ordered:
        atom_bytes.extend(s.encode("ascii"))
        atom_offsets.append(len(atom_bytes))

    # Hash table for static atoms (power of 2, load < 0.5)
    num_atoms = len(ordered)
    ht_size = 1
    while ht_size < num_atoms * 2 + 16:
        ht_size *= 2
    ht = [0] * ht_size
    for atom_id, s in enumerate(ordered, start=1):
        h = fnv1a32(s.encode("ascii"))
        slot = h & (ht_size - 1)
        while ht[slot] != 0:
            slot = (slot + 1) & (ht_size - 1)
        ht[slot] = atom_id

    # SVG/MathML adjustment maps: direct indexed arrays [u16; num_atoms + 1]
    svg_tag_src = [""] * (num_atoms + 1)
    for k, v in SVG_TAG_ADJUSTMENTS.items():
        assert k in atom_map, f"Missing SVG tag atom: {k}"
        svg_tag_src[atom_map[k]] = v

    svg_attr_src = [""] * (num_atoms + 1)
    for k, v in SVG_ATTR_ADJUSTMENTS.items():
        assert k in atom_map, f"Missing SVG attr atom: {k}"
        svg_attr_src[atom_map[k]] = v

    mathml_attr_src = [""] * (num_atoms + 1)
    assert "definitionurl" in atom_map
    mathml_attr_src[atom_map["definitionurl"]] = "definitionURL"

    # Foreign attr ns [u8; num_atoms + 1] and local names
    foreign_ns = [0] * (num_atoms + 1)
    foreign_local = [""] * (num_atoms + 1)
    for k, (ns, local) in FOREIGN_ATTRS.items():
        assert k in atom_map, f"Missing foreign attr atom: {k}"
        foreign_ns[atom_map[k]] = ns
        foreign_local[atom_map[k]] = local

    # Unified adjusted strings blob for svg tag/attr + mathml + foreign local
    adj_index = {}
    adj_strings = []
    adj_offsets = [0]
    adj_bytes = bytearray()

    def adj_str_id(s):
        if not s:
            return 0
        if s in adj_index:
            return adj_index[s]
        adj_index[s] = len(adj_strings) + 1
        adj_strings.append(s)
        adj_bytes.extend(s.encode("ascii"))
        adj_offsets.append(len(adj_bytes))
        return adj_index[s]

    svg_tag_ids = [adj_str_id(s) for s in svg_tag_src]
    svg_attr_ids = [adj_str_id(s) for s in svg_attr_src]
    mathml_attr_ids = [adj_str_id(s) for s in mathml_attr_src]
    foreign_local_ids = [adj_str_id(s) for s in foreign_local]
    atom_flags_vals = build_atom_flags(ordered, atom_map)

    for name, val in ATOM_FLAG_DEFS:
        A(f"{name} = 0x{val:04X}")
    A("")

    # ------------------------------------------------------------------------
    # Read-Only Data
    # ------------------------------------------------------------------------
    A("region rodata, align=8")
    A("")
    A("align 16")
    A("entity_node_edge_start:")
    for ln in fmt_u16(dawg["node_edge_start"]):
        A(ln)
    A("")
    A("\talign 16")
    A("entity_node_payload:")
    for ln in fmt_u16(dawg["node_payload"]):
        A(ln)
    A("")
    A("\talign 16")
    A("entity_edge_child:")
    for ln in fmt_u16(dawg["edge_child"]):
        A(ln)
    A("")
    A("\talign 16")
    A("entity_edge_label_end:")
    for ln in fmt_u16(dawg["edge_label_end"]):
        A(ln)
    A("")
    A("entity_label_data:")
    for ln in fmt_bytes(dawg["label_data"]):
        A(ln)
    A("")
    A("\talign 8")
    A("entity_payload_ptr:")
    for ln in fmt_u16(payload_offsets):
        A(ln)
    A("")
    A("entity_payload_len:")
    for ln in fmt_bytes(bytes(len(p) for p in dawg["payload_list"])):
        A(ln)
    A("")
    A("entity_payload_data:")
    for ln in fmt_bytes(bytes(payload_bytes)):
        A(ln)
    A("")
    A("\talign 8")
    A("win1252_c1_table:")
    for ln in fmt_u16(WIN1252_C1):
        A(ln)
    A("")
    A("\talign 8")
    A("atom_hash_slots:")
    for ln in fmt_u32(ht):
        A(ln)
    A("")
    A("atom_offsets:")
    for ln in fmt_u16(atom_offsets):
        A(ln)
    A("")
    A("atom_bytes:")
    for ln in fmt_bytes(bytes(atom_bytes)):
        A(ln)
    A("")
    A("adj_offsets:")
    for ln in fmt_u16(adj_offsets):
        A(ln)
    A("")
    A("adj_bytes:")
    for ln in fmt_bytes(bytes(adj_bytes)):
        A(ln)
    A("")
    A("\talign 8")
    A("svg_tag_adj_ids:")
    for ln in fmt_u16(svg_tag_ids):
        A(ln)
    A("")
    A("svg_attr_adj_ids:")
    for ln in fmt_u16(svg_attr_ids):
        A(ln)
    A("")
    A("mathml_attr_adj_ids:")
    for ln in fmt_u16(mathml_attr_ids):
        A(ln)
    A("")
    A("foreign_attr_ns_table:")
    for ln in fmt_bytes(bytes(foreign_ns)):
        A(ln)
    A("")
    A("foreign_attr_local_ids:")
    for ln in fmt_u16(foreign_local_ids):
        A(ln)
    A("")
    A("\talign 8")
    A("atom_flags_table:")
    for ln in fmt_u16(atom_flags_vals):
        A(ln)
    A("")

    # Quirks DOCTYPE tables
    def emit_str_list(prefix, items):
        offsets = [0]
        blob = bytearray()
        for s in items:
            b = s.encode("ascii")
            blob.extend(b)
            offsets.append(len(blob))
        A(f"{prefix}_offsets:")
        for ln in fmt_u16(offsets):
            A(ln)
        A(f"{prefix}_data:")
        for ln in fmt_bytes(bytes(blob)):
            A(ln)
        A("")

    emit_str_list("quirks_exact", QUIRKS_EXACT)
    emit_str_list("quirks_prefix", QUIRKS_PREFIX)
    emit_str_list("quirks_prefix_nosys", QUIRKS_PREFIX_NO_SYS)
    emit_str_list("limited_prefix", LIMITED_PREFIX)
    emit_str_list("limited_prefix_sys", LIMITED_PREFIX_HAS_SYS)

    # WHATWG Encoding Standard tables: names, sorted labels, single-byte indexes
    enc_names = encoding_meta.ENCODING_NAMES
    enc_names_offsets = [0]
    enc_names_bytes = bytearray()
    for nm in enc_names:
        b = nm.encode("ascii")
        enc_names_bytes.extend(b)
        enc_names_offsets.append(len(enc_names_bytes))

    enc_labels_sorted = sorted(encoding_meta.ENCODING_LABELS.items())
    enc_labels_offsets = [0]
    enc_labels_bytes = bytearray()
    enc_labels_ids = bytearray()
    for lab, eid in enc_labels_sorted:
        b = lab.encode("ascii")
        enc_labels_bytes.extend(b)
        enc_labels_offsets.append(len(enc_labels_bytes))
        enc_labels_ids.append(eid)

    sb_vals = []
    for nm in encoding_meta.ENCODING_SINGLE_BYTE_ORDER:
        src_nm = "ISO-8859-8" if nm == "ISO-8859-8-I" else nm
        sb_vals.extend(single_byte_tables.SINGLE_BYTE_TABLES[src_nm])

    A("enc_names_offsets:")
    for ln in fmt_u16(enc_names_offsets):
        A(ln)
    A("")
    A("enc_names_data:")
    for ln in fmt_bytes(bytes(enc_names_bytes)):
        A(ln)
    A("")
    A("enc_labels_offsets:")
    for ln in fmt_u16(enc_labels_offsets):
        A(ln)
    A("")
    A("enc_labels_data:")
    for ln in fmt_bytes(bytes(enc_labels_bytes)):
        A(ln)
    A("")
    A("\talign 8")
    A("enc_labels_ids:")
    for ln in fmt_bytes(bytes(enc_labels_ids)):
        A(ln)
    A("")
    A("\talign 16")
    A("sb_cp_tables:")
    for ln in fmt_u16(sb_vals):
        A(ln)
    A("")

    A("end")
    A("")
    A("// ============================================================================")
    A("// Public Lookup Contracts (0-2 scalar returns, <=3 GP args, 6-ABI portable)")
    A("// ============================================================================")
    A("")

    def emit_contract(name, hydro_sig, n_in, n_out, stack_net=0):
        A(f"// hydro: function {hydro_sig}")
        A(f"contract {name}")
        ins = ", ".join(f"abi.arg{i}" for i in range(n_in))
        outs = ", ".join(f"abi.ret{i}" for i in range(n_out)) if n_out else "none"
        A(f"\tinputs    {ins}")
        A(f"\toutputs   {outs}")
        A("\tclobbers  abi.volatile_gp, flags")
        A(f"\tstack_net {stack_net}")
        A("end")
        A("")

    emit_contract("entity_step", "entity_step(state: u32, byte: u8): (u32, u32)", 2, 2)
    emit_contract("entity_payload", "entity_payload(payload_idx: u32): (*const u8, u64)", 1, 2)
    emit_contract("win1252_c1_cp", "win1252_c1_cp(cp: u32): u32", 1, 1)
    emit_contract("static_atom_lookup", "static_atom_lookup(ptr: *const u8, len: u64): u32", 2, 1)
    emit_contract("static_atom_str", "static_atom_str(atom_id: u32): (*const u8, u64)", 1, 2)
    emit_contract("svg_tag_adjusted_str", "svg_tag_adjusted_str(atom_id: u32): (*const u8, u64)", 1, 2)
    emit_contract("svg_attr_adjusted_str", "svg_attr_adjusted_str(atom_id: u32): (*const u8, u64)", 1, 2)
    emit_contract("mathml_attr_adjusted_str", "mathml_attr_adjusted_str(atom_id: u32): (*const u8, u64)", 1, 2)
    emit_contract("foreign_attr_ns", "foreign_attr_ns(atom_id: u32): u32", 1, 1)
    emit_contract("foreign_attr_local", "foreign_attr_local(atom_id: u32): (*const u8, u64)", 1, 2)
    emit_contract("doctype_pubid_quirks", "doctype_pubid_quirks(pub_ptr: *const u8, pub_len: u64, has_sys: u32): u32", 3, 1)
    emit_contract("encoding_lookup", "encoding_lookup(ptr: *const u8, len: u64): u32", 2, 1)
    emit_contract("encoding_name", "encoding_name(enc_id: u32): (*const u8, u64)", 1, 2)
    emit_contract("single_byte_cp", "single_byte_cp(enc_id: u32, byte: u32): u32", 2, 1)

    A("// hydro: function atom_flags(atom_id: u32): u32")
    A("contract atom_flags")
    A("\tinputs    abi.arg0")
    A("\toutputs   abi.ret0")
    A("\tclobbers  abi.volatile_gp, flags")
    A("\tstack_max 0")
    A("\tstack_net 0")
    A("end")
    A("")

    A("region text, align=16")
    A("")
    A(f"\tSTATIC_ATOM_COUNT = {num_atoms}")
    A(f"\tATOM_HASH_MASK = {ht_size - 1}")
    A(f"\tATOM_HASH_STEPS = {ht_size}")
    A("\tENTITY_NUM_STATES = " + str(dawg["num_states"]))
    A("\tENTITY_NUM_EDGES = " + str(len(dawg["edge_child"])))
    A("\tENTITY_PAYLOAD_COUNT = " + str(len(dawg["payload_list"])))
    A("\tENC_COUNT = " + str(len(enc_names)))
    A("\tENC_LABEL_COUNT = " + str(len(enc_labels_sorted)))
    A("\tENC_SINGLE_BYTE_COUNT = " + str(len(encoding_meta.ENCODING_SINGLE_BYTE_ORDER)))
    A("")

    def emit_template(src):
        for ln in src.strip("\n").split("\n"):
            n = len(ln) - len(ln.lstrip(" "))
            A("\t" * (n // 4) + ln[n:])

    emit_template(r"""
align 4
entity_step:
    do
        let arg_a @ abi.arg0, arg_b @ abi.arg1
        let ret_a @ abi.ret0, ret_b @ abi.ret1
        let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
        let val @ abi.t0, tmp @ abi.t1
        frame save abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(le: u64, ls: u64, llen: u64, e_v: u64, hi_v: u64, nst: u64, pl: u64, info_v: u64), align 16
            sv0 := arg_a
            sv1 := arg_b
            sv1 &= 0xFF
            sv2 = sv0
            sv2 &= 0xFFFF
            if sv2 ~= 0 then
                // Inside a radix edge: e = (state & 0xFFFF) - 1, pos = state >> 16
                sv3 = sv2
                sv3 -= 1
                if sv3 >=u ENTITY_NUM_EDGES then
                    ret_a = 0
                    ret_b = 0
                    goto .done
                end
                sv4 = sv0
                sv4 >>= 16
                addr.near @val, entity_edge_label_end
                tmp = sv3
                tmp <<= 1
                val += tmp
                tmp = mem16[val]
                mem64[stack + frame.le] = tmp
                if sv3 == 0 then
                    tmp = 0
                    mem64[stack + frame.ls] = tmp
                else
                    val -= 2
                    tmp = mem16[val]
                    mem64[stack + frame.ls] = tmp
                end
                val = mem64[stack + frame.le]
                tmp = mem64[stack + frame.ls]
                val -= tmp
                mem64[stack + frame.llen] = val
                if sv4 >=u val then
                    ret_a = 0
                    ret_b = 0
                    goto .done
                end
                addr.near @val, entity_label_data
                tmp = mem64[stack + frame.ls]
                val += tmp
                val += sv4
                val = mem8[val]
                if val ~= sv1 then
                    ret_a = 0
                    ret_b = 0
                    goto .done
                end
                sv4 += 1
                val = mem64[stack + frame.llen]
                if sv4 <u val then
                    val = sv4
                    val <<= 16
                    tmp = sv3
                    tmp += 1
                    val |= tmp
                    ret_a = val
                    ret_b = 0
                    goto .done
                end
                // Reached child node
                addr.near @val, entity_edge_child
                tmp = sv3
                tmp <<= 1
                tmp = mem16[val + tmp]
                mem64[stack + frame.nst] = tmp
                addr.near @val, entity_node_payload
                tmp <<= 1
                tmp = mem16[val + tmp]
                mem64[stack + frame.pl] = tmp
                val = 0
                mem64[stack + frame.info_v] = val
                val = 0xFFFF
                if tmp ~= val then
                    val = tmp
                    movi @tmp, 0x80000000
                    val |= tmp
                    if sv1 == 59 then
                        movi @tmp, 0x40000000
                        val |= tmp
                    end
                    mem64[stack + frame.info_v] = val
                end
                val = mem64[stack + frame.nst]
                val <<= 16
                ret_a = val
                ret_b = mem64[stack + frame.info_v]
                goto .done
            else
                // At node boundary: node_id = state >> 16 (0 means root = 1)
                sv0 >>= 16
                if sv0 == 0 then
                    sv0 = 1
                end
                if sv0 >u ENTITY_NUM_STATES then
                    ret_a = 0
                    ret_b = 0
                    goto .done
                end
                addr.near @val, entity_node_edge_start
                tmp = sv0
                tmp -= 1
                tmp <<= 1
                val += tmp
                tmp = mem16[val]
                mem64[stack + frame.e_v] = tmp
                val += 2
                tmp = mem16[val]
                mem64[stack + frame.hi_v] = tmp
                val = mem64[stack + frame.e_v]
                tmp = mem64[stack + frame.hi_v]
                while val <u tmp do
                    sv3 = val
                    addr.near @val, entity_edge_label_end
                    tmp = sv3
                    tmp <<= 1
                    val += tmp
                    tmp = mem16[val]
                    mem64[stack + frame.le] = tmp
                    if sv3 == 0 then
                        tmp = 0
                        mem64[stack + frame.ls] = tmp
                    else
                        val -= 2
                        tmp = mem16[val]
                        mem64[stack + frame.ls] = tmp
                    end
                    addr.near @val, entity_label_data
                    tmp = mem64[stack + frame.ls]
                    val += tmp
                    val = mem8[val]
                    if val == sv1 then
                        val = mem64[stack + frame.le]
                        tmp = mem64[stack + frame.ls]
                        val -= tmp
                        mem64[stack + frame.llen] = val
                        if val == 1 then
                            addr.near @val, entity_edge_child
                            tmp = sv3
                            tmp <<= 1
                            tmp = mem16[val + tmp]
                            mem64[stack + frame.nst] = tmp
                            addr.near @val, entity_node_payload
                            tmp <<= 1
                            tmp = mem16[val + tmp]
                            mem64[stack + frame.pl] = tmp
                            val = 0
                            mem64[stack + frame.info_v] = val
                            val = 0xFFFF
                            if tmp ~= val then
                                val = tmp
                                movi @tmp, 0x80000000
                                val |= tmp
                                if sv1 == 59 then
                                    movi @tmp, 0x40000000
                                    val |= tmp
                                end
                                mem64[stack + frame.info_v] = val
                            end
                            val = mem64[stack + frame.nst]
                            val <<= 16
                            ret_a = val
                            ret_b = mem64[stack + frame.info_v]
                            goto .done
                        else
                            val = 1
                            val <<= 16
                            tmp = sv3
                            tmp += 1
                            val |= tmp
                            ret_a = val
                            ret_b = 0
                            goto .done
                        end
                    end
                    val = mem64[stack + frame.e_v]
                    val += 1
                    mem64[stack + frame.e_v] = val
                    tmp = mem64[stack + frame.hi_v]
                end
                ret_a = 0
                ret_b = 0
                goto .done
            end
            .done:
        end
        ret
    end
""")

    emit_template(r"""
align 4
entity_payload:
    do
        let arg_a @ abi.arg0
        let ret_a @ abi.ret0, ret_b @ abi.ret1
        let val @ abi.t0, tmp @ abi.t1
        if arg_a >=u ENTITY_PAYLOAD_COUNT then
            ret_a = 0
            ret_b = 0
            ret
        end
        addr.near @val, entity_payload_len
        val += arg_a
        ret_b = mem8[val]
        addr.near @val, entity_payload_ptr
        tmp = arg_a
        tmp <<= 1
        tmp = mem16[val + tmp]
        addr.near @val, entity_payload_data
        val += tmp
        ret_a = val
        ret
    end
""")

    emit_template(r"""
align 4
win1252_c1_cp:
    do
        let arg_a @ abi.arg0
        let ret_a @ abi.ret0
        let val @ abi.t0, tmp @ abi.t1
        if arg_a <u 0x80 then
            ret_a := arg_a
            ret
        end
        if arg_a >u 0x9F then
            ret_a := arg_a
            ret
        end
        addr.near @val, win1252_c1_table
        tmp = arg_a
        tmp -= 0x80
        tmp <<= 1
        ret_a = mem16[val + tmp]
        ret
    end
""")

    emit_template(r"""
align 4
static_atom_lookup:
    do
        let arg_a @ abi.arg0, arg_b @ abi.arg1
        let a2 @ abi.arg2, a3 @ abi.arg3
        let ret_a @ abi.ret0
        let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
        let val @ abi.t0, tmp @ abi.t1
        frame save abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, align 16
            sv0 := arg_a
            sv1 := arg_b
            if sv1 == 0 then
                ret_a = 0
                goto .done
            end
            movi @sv2, 0x811C9DC5
            movi @sv3, 0x01000193
            a2 := sv0
            a3 := sv1
            while a3 >u 0 do
                val = mem8[a2]
                if val >=u 0x41 then
                    if val <=u 0x5A then
                        val += 32
                    end
                end
                sv2 ^= val
                sv2 *= sv3
                a2 += 1
                a3 -= 1
            end
            sv2 &= ATOM_HASH_MASK
            sv3 = 0
            addr.near @sv4, atom_hash_slots
            while sv3 <u ATOM_HASH_STEPS do
                val = mem32[sv4 + sv2 * 4]
                if val == 0 then
                    ret_a = 0
                    goto .done
                end
                a2 := val
                addr.near @tmp, atom_offsets
                val -= 1
                val <<= 1
                tmp += val
                a3 = mem16[tmp]
                val = mem16[tmp + 2]
                val -= a3
                if val == sv1 then
                    addr.near @tmp, atom_bytes
                    tmp += a3
                    a3 := tmp
                    ret_a = 0
                    while ret_a <u sv1 do
                        val = mem8[sv0 + ret_a]
                        if val >=u 0x41 then
                            if val <=u 0x5A then
                                val += 32
                            end
                        end
                        tmp = mem8[a3 + ret_a]
                        if val ~= tmp then
                            goto .next_slot
                        end
                        ret_a += 1
                    end
                    ret_a := a2
                    goto .done
                end
                .next_slot:
                sv2 += 1
                sv2 &= ATOM_HASH_MASK
                sv3 += 1
            end
            ret_a = 0
            .done:
        end
        ret
    end
""")

    emit_template(r"""
align 4
static_atom_str:
    do
        let arg_a @ abi.arg0
        let ret_a @ abi.ret0, ret_b @ abi.ret1
        let val @ abi.t0, tmp @ abi.t1
        if arg_a == 0 then
            ret_a = 0
            ret_b = 0
            ret
        end
        if arg_a >u STATIC_ATOM_COUNT then
            ret_a = 0
            ret_b = 0
            ret
        end
        addr.near @val, atom_offsets
        tmp = arg_a
        tmp -= 1
        tmp <<= 1
        val += tmp
        tmp = mem16[val]
        val += 2
        val = mem16[val]
        ret_b = val
        ret_b -= tmp
        addr.near @val, atom_bytes
        val += tmp
        ret_a = val
        ret
    end
""")

    def emit_adj_fn(fname, table_label):
        emit_template(r"""
align 4
__FNAME__:
    do
        let arg_a @ abi.arg0
        let ret_a @ abi.ret0, ret_b @ abi.ret1
        let val @ abi.t0, tmp @ abi.t1
        if arg_a == 0 then
            ret_a = 0
            ret_b = 0
            ret
        end
        if arg_a >u STATIC_ATOM_COUNT then
            ret_a = 0
            ret_b = 0
            ret
        end
        addr.near @val, __TABLE__
        tmp = arg_a
        tmp <<= 1
        val += tmp
        tmp = mem16[val]
        if tmp == 0 then
            ret_a = 0
            ret_b = 0
            ret
        end
        tmp -= 1
        tmp <<= 1
        addr.near @val, adj_offsets
        val += tmp
        tmp = mem16[val]
        ret_a = tmp
        val += 2
        val = mem16[val]
        ret_b = val
        ret_b -= ret_a
        addr.near @val, adj_bytes
        val += ret_a
        ret_a = val
        ret
    end
""".replace("__FNAME__", fname).replace("__TABLE__", table_label))

    emit_adj_fn("svg_tag_adjusted_str", "svg_tag_adj_ids")
    emit_adj_fn("svg_attr_adjusted_str", "svg_attr_adj_ids")
    emit_adj_fn("mathml_attr_adjusted_str", "mathml_attr_adj_ids")
    emit_adj_fn("foreign_attr_local", "foreign_attr_local_ids")

    emit_template(r"""
align 4
foreign_attr_ns:
    do
        let arg_a @ abi.arg0
        let ret_a @ abi.ret0
        let val @ abi.t0
        if arg_a == 0 then
            ret_a = 0
            ret
        end
        if arg_a >u STATIC_ATOM_COUNT then
            ret_a = 0
            ret
        end
        addr.near @val, foreign_attr_ns_table
        val += arg_a
        ret_a = mem8[val]
        ret
    end
""")

    # doctype_pubid_quirks: 5 inline ASCII case-insensitive table checks
    lines_q = []
    def Q(s):
        lines_q.append(s)

    Q("align 4")
    Q("doctype_pubid_quirks:")
    Q("    do")
    Q("        let arg_a @ abi.arg0, arg_b @ abi.arg1, arg_c @ abi.arg2")
    Q("        let ret_a @ abi.ret0")
    Q("        let val @ abi.t0, tmp @ abi.t1")
    Q("        frame save locals(ptr_v: u64, len_v: u64, sys_v: u64, i_v: u64, oa_v: u64, pl_v: u64, bo_v: u64, bd_v: u64, j_v: u64, ok_v: u64, c1_v: u64), align 16")
    Q("            mem64[stack + frame.ptr_v] = arg_a")
    Q("            mem64[stack + frame.len_v] = arg_b")
    Q("            mem64[stack + frame.sys_v] = arg_c")
    Q("            val = mem64[stack + frame.len_v]")
    Q("            if val == 0 then")
    Q("                ret_a = 0")
    Q("                goto .done")
    Q("            end")

    def emit_q_table(prefix, count, exact, ret_code, need_sys):
        base = "            "
        body = base
        if need_sys == 0:
            Q(base + "tmp = mem64[stack + frame.sys_v]")
            Q(base + "if tmp == 0 then")
            body = base + "    "
        elif need_sys == 1:
            Q(base + "tmp = mem64[stack + frame.sys_v]")
            Q(base + "if tmp ~= 0 then")
            body = base + "    "
        Q(body + f"addr.near @val, {prefix}_offsets")
        Q(body + "mem64[stack + frame.bo_v] = val")
        Q(body + f"addr.near @val, {prefix}_data")
        Q(body + "mem64[stack + frame.bd_v] = val")
        Q(body + "val = 0")
        Q(body + "mem64[stack + frame.i_v] = val")
        Q(body + "val = mem64[stack + frame.i_v]")
        Q(body + f"while val <u {count} do")
        loop = body + "    "
        Q(loop + "val = mem64[stack + frame.bo_v]")
        Q(loop + "tmp = mem64[stack + frame.i_v]")
        Q(loop + "tmp <<= 1")
        Q(loop + "val += tmp")
        Q(loop + "tmp = mem16[val]")
        Q(loop + "mem64[stack + frame.oa_v] = tmp")
        Q(loop + "val += 2")
        Q(loop + "val = mem16[val]")
        Q(loop + "tmp = mem64[stack + frame.oa_v]")
        Q(loop + "val -= tmp")
        Q(loop + "mem64[stack + frame.pl_v] = val")
        Q(loop + "tmp = mem64[stack + frame.len_v]")
        if exact:
            Q(loop + "if val == tmp then")
        else:
            Q(loop + "if val <=u tmp then")
        match = loop + "    "
        Q(match + "val = 0")
        Q(match + "mem64[stack + frame.j_v] = val")
        Q(match + "val = 1")
        Q(match + "mem64[stack + frame.ok_v] = val")
        Q(match + "val = 0")
        Q(match + "tmp = mem64[stack + frame.pl_v]")
        Q(match + "while val <u tmp do")
        inner = match + "    "
        Q(inner + "tmp = mem64[stack + frame.ptr_v]")
        Q(inner + "tmp += val")
        Q(inner + "tmp = mem8[tmp]")
        Q(inner + "mem64[stack + frame.c1_v] = tmp")
        Q(inner + "tmp = mem64[stack + frame.bd_v]")
        Q(inner + "val = mem64[stack + frame.oa_v]")
        Q(inner + "tmp += val")
        Q(inner + "val = mem64[stack + frame.j_v]")
        Q(inner + "tmp += val")
        Q(inner + "tmp = mem8[tmp]")
        Q(inner + "val = mem64[stack + frame.c1_v]")
        Q(inner + "if val >=u 0x41 then")
        Q(inner + "    if val <=u 0x5A then")
        Q(inner + "        val += 32")
        Q(inner + "    end")
        Q(inner + "end")
        Q(inner + "if val ~= tmp then")
        Q(inner + "    val = 0")
        Q(inner + "    mem64[stack + frame.ok_v] = val")
        Q(inner + "    break")
        Q(inner + "end")
        Q(inner + "val = mem64[stack + frame.j_v]")
        Q(inner + "val += 1")
        Q(inner + "mem64[stack + frame.j_v] = val")
        Q(inner + "tmp = mem64[stack + frame.pl_v]")
        Q(match + "end")
        Q(match + "val = mem64[stack + frame.ok_v]")
        Q(match + "if val ~= 0 then")
        Q(match + f"    ret_a = {ret_code}")
        Q(match + "    goto .done")
        Q(match + "end")
        Q(loop + "end")
        Q(loop + "val = mem64[stack + frame.i_v]")
        Q(loop + "val += 1")
        Q(loop + "mem64[stack + frame.i_v] = val")
        Q(body + "end")
        if need_sys != -1:
            Q(base + "end")

    emit_q_table("quirks_exact", len(QUIRKS_EXACT), True, 1, -1)
    emit_q_table("quirks_prefix", len(QUIRKS_PREFIX), False, 1, -1)
    emit_q_table("quirks_prefix_nosys", len(QUIRKS_PREFIX_NO_SYS), False, 1, 0)
    emit_q_table("limited_prefix", len(LIMITED_PREFIX), False, 2, -1)
    emit_q_table("limited_prefix_sys", len(LIMITED_PREFIX_HAS_SYS), False, 2, 1)

    Q("            ret_a = 0")
    Q("            .done:")
    Q("        end")
    Q("        ret")
    Q("    end")
    for ln in lines_q:
        n = len(ln) - len(ln.lstrip(" "))
        A("\t" * (n // 4) + ln[n:])

    # ------------------------------------------------------------------------
    # WHATWG Encoding Standard lookups: encoding_lookup, encoding_name, single_byte_cp
    # ------------------------------------------------------------------------
    emit_template(r"""
align 4
encoding_lookup:
    do
        let arg_a @ abi.arg0, arg_b @ abi.arg1
        let ret_a @ abi.ret0
        let sv0 @ abi.s0, sv1 @ abi.s1, sv2 @ abi.s2, sv3 @ abi.s3, sv4 @ abi.s4
        let val @ abi.t0, tmp @ abi.t1
        frame save abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(lo_v: u64, hi_v: u64, mid_v: u64, off0: u64, off1: u64, j_v: u64, pl_v: u64, c1_v: u64, c2_v: u64, cmp_v: u64), align 16
            sv0 := arg_a
            sv1 := arg_b
            // Trim leading ASCII whitespace
            sv2 = 1
            while sv2 ~= 0 do
                if sv1 == 0 then
                    sv2 = 0
                else
                    val = mem8[sv0]
                    sv2 = 0
                    if val == 0x20 then
                        sv2 = 1
                    end
                    if val == 0x09 then
                        sv2 = 1
                    end
                    if val == 0x0A then
                        sv2 = 1
                    end
                    if val == 0x0C then
                        sv2 = 1
                    end
                    if val == 0x0D then
                        sv2 = 1
                    end
                    if sv2 ~= 0 then
                        sv0 += 1
                        sv1 -= 1
                    end
                end
            end
            // Trim trailing ASCII whitespace
            sv2 = 1
            while sv2 ~= 0 do
                if sv1 == 0 then
                    sv2 = 0
                else
                    tmp = sv1
                    tmp -= 1
                    val = sv0
                    val += tmp
                    val = mem8[val]
                    sv2 = 0
                    if val == 0x20 then
                        sv2 = 1
                    end
                    if val == 0x09 then
                        sv2 = 1
                    end
                    if val == 0x0A then
                        sv2 = 1
                    end
                    if val == 0x0C then
                        sv2 = 1
                    end
                    if val == 0x0D then
                        sv2 = 1
                    end
                    if sv2 ~= 0 then
                        sv1 -= 1
                    end
                end
            end
            if sv1 == 0 then
                ret_a = 0
                goto .done
            end
            val = 0
            mem64[stack + frame.lo_v] = val
            val = ENC_LABEL_COUNT
            mem64[stack + frame.hi_v] = val
            val = mem64[stack + frame.lo_v]
            tmp = mem64[stack + frame.hi_v]
            while val <u tmp do
                val += tmp
                val >>= 1
                mem64[stack + frame.mid_v] = val
                addr.near @val, enc_labels_offsets
                tmp = mem64[stack + frame.mid_v]
                tmp <<= 1
                val += tmp
                tmp = mem16[val]
                mem64[stack + frame.off0] = tmp
                val += 2
                val = mem16[val]
                tmp = mem64[stack + frame.off0]
                val -= tmp
                mem64[stack + frame.pl_v] = val
                tmp = 0
                mem64[stack + frame.j_v] = tmp
                mem64[stack + frame.cmp_v] = tmp
                tmp = mem64[stack + frame.pl_v]
                while tmp >u 0 do
                    val = mem64[stack + frame.j_v]
                    tmp = mem64[stack + frame.pl_v]
                    if val <u tmp then
                        tmp = sv1
                        if val >=u tmp then
                            val = 2
                            mem64[stack + frame.cmp_v] = val
                            break
                        end
                        tmp = sv0
                        tmp += val
                        tmp = mem8[tmp]
                        if tmp >=u 0x41 then
                            if tmp <=u 0x5A then
                                tmp += 32
                            end
                        end
                        mem64[stack + frame.c1_v] = tmp
                        addr.near @tmp, enc_labels_data
                        val = mem64[stack + frame.off0]
                        tmp += val
                        val = mem64[stack + frame.j_v]
                        tmp += val
                        tmp = mem8[tmp]
                        mem64[stack + frame.c2_v] = tmp
                        val = mem64[stack + frame.c1_v]
                        if val ~= tmp then
                            if val <u tmp then
                                val = 1
                            else
                                val = 3
                            end
                            mem64[stack + frame.cmp_v] = val
                            break
                        end
                        val = mem64[stack + frame.j_v]
                        val += 1
                        mem64[stack + frame.j_v] = val
                    else
                        break
                    end
                    tmp = mem64[stack + frame.pl_v]
                    // stop when j reached pl
                    val = mem64[stack + frame.j_v]
                    if val >=u tmp then
                        break
                    end
                end
                val = mem64[stack + frame.cmp_v]
                if val == 0 then
                    val = mem64[stack + frame.j_v]
                    tmp = mem64[stack + frame.pl_v]
                    if val <u tmp then
                        val = 2
                    else
                        if tmp <u sv1 then
                            val = 3
                        else
                            val = 0
                        end
                    end
                end
                if val == 0 then
                    addr.near @val, enc_labels_ids
                    tmp = mem64[stack + frame.mid_v]
                    val += tmp
                    val = mem8[val]
                    ret_a = val
                    goto .done
                end
                if val == 3 then
                    tmp = mem64[stack + frame.mid_v]
                    tmp += 1
                    mem64[stack + frame.lo_v] = tmp
                else
                    tmp = mem64[stack + frame.mid_v]
                    mem64[stack + frame.hi_v] = tmp
                end
                val = mem64[stack + frame.lo_v]
                tmp = mem64[stack + frame.hi_v]
            end
            ret_a = 0
            .done:
        end
        ret
    end
""")

    emit_template(r"""
align 4
encoding_name:
    do
        let arg_a @ abi.arg0
        let ret_a @ abi.ret0, ret_b @ abi.ret1
        let val @ abi.t0, tmp @ abi.t1
        if arg_a == 0 then
            ret_a = 0
            ret_b = 0
            ret
        end
        if arg_a >u ENC_COUNT then
            ret_a = 0
            ret_b = 0
            ret
        end
        addr.near @val, enc_names_offsets
        tmp = arg_a
        tmp -= 1
        tmp <<= 1
        val += tmp
        tmp = mem16[val]
        val += 2
        val = mem16[val]
        ret_b = val
        ret_b -= tmp
        addr.near @val, enc_names_data
        val += tmp
        ret_a = val
        ret
    end
""")

    emit_template(r"""
align 4
single_byte_cp:
    do
        let arg_a @ abi.arg0, arg_b @ abi.arg1
        let ret_a @ abi.ret0
        let val @ abi.t0, tmp @ abi.t1
        if arg_b <u 0x80 then
            ret_a = arg_b
            ret
        end
        if arg_a == 5 then
            // x-user-defined: 0x80..0xFF -> U+F780..U+F7FF
            tmp = arg_b
            tmp -= 0x80
            movi @val, 0xF780
            tmp += val
            ret_a = tmp
            ret
        end
        if arg_a <u 6 then
            ret_a = 0xFFFD
            ret
        end
        if arg_a >u 33 then
            ret_a = 0xFFFD
            ret
        end
        addr.near @val, sb_cp_tables
        tmp = arg_a
        tmp -= 6
        tmp <<= 7
        val += tmp
        val += tmp
        tmp = arg_b
        tmp &= 0xFF
        tmp -= 0x80
        tmp <<= 1
        val += tmp
        ret_a = mem16[val]
        ret
    end
""")

    emit_template(r"""
align 4
atom_flags:
    do
        let arg_a @ abi.arg0
        let ret_a @ abi.ret0
        let val @ abi.t0
        if arg_a >u STATIC_ATOM_COUNT then
            ret_a = 0
            ret
        end
        addr.near @val, atom_flags_table
        ret_a = mem16[val + arg_a * 2]
        ret
    end
""")

    A("end")

    asm_src = "\n".join(L) + "\n"
    return asm_src, {
        "dawg": dawg,
        "payload_bytes": len(payload_bytes),
        "atom_bytes": len(atom_bytes),
        "adj_bytes": len(adj_bytes),
        "ht_size": ht_size,
    }
def main():
    ordered, atom_map = build_atoms()
    dawg = build_entity_dawg()
    verify_dawg(dawg)

    hydro_src = generate_hydro(ordered, atom_map)
    hydro_path = os.path.join(ROOT, "src", "atoms_defs.hydro")
    os.makedirs(os.path.dirname(hydro_path), exist_ok=True)
    with open(hydro_path, "w", encoding="utf-8") as f:
        f.write(hydro_src)

    enc_src = generate_encoding_defs()
    enc_path = os.path.join(ROOT, "src", "encoding_defs.hydro")
    with open(enc_path, "w", encoding="utf-8") as f:
        f.write(enc_src)

    asm_src, meta = generate_asm(ordered, atom_map, dawg)
    asm_path = os.path.join(ROOT, "hypertext", "tables.asm")
    os.makedirs(os.path.dirname(asm_path), exist_ok=True)
    with open(asm_path, "w", encoding="utf-8") as f:
        f.write(asm_src)

    dawg = meta["dawg"]
    print(f"Generated {hydro_path}: {len(ordered)} static atoms")
    print(f"Generated {enc_path}: {len(encoding_meta.ENCODING_NAMES)} encodings, {len(encoding_meta.ENCODING_LABELS)} labels")
    print(
        f"Generated {asm_path}: "
        f"{dawg['num_states']} radix-DAWG states, {len(dawg['edge_child'])} edges, "
        f"{len(dawg['label_data'])} label bytes, "
        f"{len(dawg['payload_list'])} payloads ({meta['payload_bytes']} B), "
        f"atoms blob {meta['atom_bytes']} B, adj blob {meta['adj_bytes']} B, "
        f"atom hash table {meta['ht_size']} slots ({meta['ht_size']*4} B)"
    )


if __name__ == "__main__":
    main()
