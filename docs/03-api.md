# API

Namespace `yurba::svg`, header `yurba/svg/svg.h`. A `Document` and its elements are used from one thread at a time;
separate documents can be used on separate threads.

## `Document`

| Member | What it does |
| --- | --- |
| `static loadFromFile(filename)`, `static loadFromData(data[, length])` | Parses a document. Null if it isn't SVG. |
| `static create()` | An empty `<svg>` to build with `Element::appendChild` (below). |
| `finishBuild()` | Ends building: applies the text of the `<style>` elements and resolves `<use>`. |
| `width()`, `height()` | The intrinsic size, from `width`/`height` or the `viewBox`. |
| `boundingBox()` | The box of everything drawn. |
| `record()` | The document as drawing commands, in document units (below). |
| `elementFromPoint(x, y)` | The topmost element whose shape contains the point, in document units. |
| `getElementById(id)`, `querySelectorAll(selector)`, `documentElement()` | Finding elements. |
| `applyStyleSheet(css)` | Adds a style sheet after loading. |
| `updateLayout()`, `forceLayout()` | Lays the document out after changes; recording and the query calls do it when needed. |

## `Element`

A handle: copying it does not copy the element. A null handle (`!element`) comes back when nothing is found.

| Member | What it does |
| --- | --- |
| `getAttribute`, `setAttribute`, `hasAttribute` | Attributes; a change is laid out on the next recording or query call. |
| `getLocalMatrix()`, `getGlobalMatrix()` | Its transform, and the one to document units. |
| `getBoundingBox()`, `getLocalBoundingBox()`, `getGlobalBoundingBox()` | Its box with stroke, in its own, parent and document units. |
| `getFillBoundingBox()` | Its box without stroke and markers, as `getBBox()` in browsers. |
| `sourceOffset()` | Where its tag starts in the loaded text; `-1` for the copies `<use>` makes. |
| `parentElement()`, `children()` | The tree. |

## `Bitmap`

Premultiplied ARGB, 32 bits a pixel. Copies share the pixels.

| Member | What it does |
| --- | --- |
| `Bitmap(width, height)` | A new transparent bitmap. |
| `data()`, `width()`, `height()`, `stride()`, `isNull()` | The pixels. |
| `writeToPng(filename)` | Writes a PNG file; false if it can't. |

`Matrix` is an affine transform (`a b c d e f`) with `translate`, `scale`, `rotate`, `shear`, `multiply`, `invert`.
`Box` is `x y w h` with `transform`.

## Recording

`Document::record()` returns a `record::List` (`yurba/svg/record.h`); each call records the document anew.

| `record::Command` field | Meaning |
| --- | --- |
| `type` | `Fill`, `Stroke`, `ClipPath`, `ClipRect`, `Save`, `Restore`, `Group`, `DrawImage`, `ApplyMask`, `ApplyFilter` |
| `matrix` | `a b c d e f`, from the path's units to document units |
| `verbs`, `points` | The path: `0` move (1 point), `1` line (1), `2` cubic (3), `3` close (0); `x y` per point |
| `rule` | `0` nonzero, `1` evenodd: fills and clips |
| `paint` | `record::Paint`: `Color` (straight RGBA), `Linear` (`x1 y1 x2 y2`), `Radial` (`cx cy r fx fy`), `Pattern` (the size of a tile, its drawing in `tile`, `opacity`); gradient `stops` as `offset r g b a`, its own `matrix`, `spread` `0` pad, `1` reflect, `2` repeat |
| `width`, `cap`, `join`, `miter`, `dashes`, `dashOffset` | The stroke |
| `rect` | `ClipRect`, `DrawImage`: `x y w h`; `Group`: where it shows, in document units |
| `group`, `opacity` | `Group`: a nested list drawn into a layer, then with the opacity |
| `group`, `luminance` | `ApplyMask`: what the list drew so far is multiplied by the alpha of this nested list, with `luminance` by its luminance too |
| `image`, `source` | `DrawImage`: premultiplied ARGB pixels and the part of them to draw |
| `filter` | `ApplyFilter`: what the list drew so far goes through these steps |
| `cache` | Free for the renderer (a built geometry or brush) |

Text is recorded as the paths of its glyphs. Masks and filters come after the drawing commands of their list.
`List::points` and `List::count` give its size, groups and tiles included.

A `record::Filter` is a list of steps: each makes an image from `SourceGraphic`, `SourceAlpha` or earlier steps, and
the last one is the result. `feDropShadow` becomes a blur, an offset, a flood and two composites.

| Function | What it does |
| --- | --- |
| `record::serialize(list)` | The list as bytes, its images included, each once. |
| `record::parse(data, size, maxCommands, maxPoints)` | The list again; null for damaged bytes and for a list over the limits. |

## Drawing with YurbaDisplay

Header `yurba/svg/draw.h`, target `yurba-svg-draw`.

| Function | What it does |
| --- | --- |
| `isDrawable(list)` | The list has something to draw, at most 4000 commands and 60000 points. |
| `drawList(context, list, toTarget, width, height)` | Draws what is inside `0 0 width height` of document units. `toTarget` takes them to the context's pixels. Several threads may draw one list at once. |
| `renderToBitmap(document, width, height)` | The document drawn in software into a new bitmap. `-1` for a side keeps the aspect ratio, both `-1` gives the intrinsic size. Null for a document without a size. |

## Path data

| Function | What it does |
| --- | --- |
| `parsePath(data, verbs, points)` | Adds SVG path data as the `verbs` and `points` of a command; arcs and quadratic curves become cubic ones. False if there is a mistake in it: what comes before is added. |

## Building from elements

For a host that already has the tree (an inline `<svg>` in an HTML parser). Start with `Document::create()`, then:

| `Element` member | What it does |
| --- | --- |
| `appendChild(tag)` | A new last child; a null element for an unknown tag, whose subtree would not be drawn. |
| `appendText(text)` | Text of a `<text>`, `<tspan>`, `<textPath>` or `<style>`. |
| `setMarkupAttribute(name, value)` | An attribute as markup gives it: style sheets and `style` override it. |
| `setSourceOffset(offset)` | The value `sourceOffset()` returns. |
| `setSkipped(true)` | Kept for `<use>` to reference, but not drawn or hit. |

Then `Document::finishBuild()`.

## `<foreignObject>`

The library draws nothing for a `<foreignObject>`; the host draws its content with these:

| `Element` member | What it gives |
| --- | --- |
| `foreignObjectBox(box)` | Its `x y width height`; false for another element. |
| `getGlobalMatrix()` | The transform to document units. |
| `clipPathData(toTarget, data, evenodd)` | Its own `clip-path` as SVG path data, transformed by `toTarget`; empty if it clips everything, false if it has none. |
| `opacity()` | Its own opacity. |
| `rendered()` | False if it or an ancestor is not drawn (`display: none`, inside `<defs>`, skipped). |
| `filter(blurX, blurY)` | `Filter::None`, `Filter::Blur` (a single Gaussian blur, its deviations in its own units) or `Filter::Other`. |

## Fonts

Text uses the installed fonts. A family without the wanted weight or style gets a synthetic one from DirectWrite. Add
fonts with:

| Function | What it does |
| --- | --- |
| `addFontFaceFromFile(family, bold, italic, filename)` | A font from a file. |
| `addFontFaceFromData(family, bold, italic, data, length, destroy, closure)` | A font from memory; `destroy(closure)` runs when the library no longer needs it. |

Next: [Architecture](04-architecture.md).
