# Architecture

## Source layout

```
include/yurba/svg/svg.h     the whole public API
src/svgparser.cpp           markup and CSS into elements; building without markup
src/svgproperty.*           attribute values: lengths, paints, transforms, paths
src/svglayoutstate.*        the cascade: presentation attributes, style sheets, inheritance
src/svgelement.*            elements, layout, hit testing, clip paths, masks, markers, filters
src/svggeometryelement.*    shapes and paths, the outline hit test
src/svgpaintelement.*       gradients and patterns
src/svgtextelement.*        text, <tspan>, <textPath>
src/svgrenderstate.*        the state passed down while drawing
src/graphics.*              Canvas over plutovg, paths, fonts, the recording canvas
src/svg.cpp                 Document, Element, Bitmap, Matrix: the public classes
third_party/plutovg/        the rasterizer
```

## From markup to pixels

1. **Parse**: `svgparser.cpp` builds the element tree and collects `<style>` text. Building from elements makes the
   same tree without the parser.
2. **Style**: style sheets, then `style` attributes, are matched against the tree; presentation attributes come
   below them. Inherited values are resolved per element.
3. **Layout**: lengths, the `viewBox`, `<use>` references and the boxes of every element are computed. Changes mark
   the document for a new layout, which the next drawing or query call runs.
4. **Render**: each element draws into a `Canvas` with its transform. Opacity, masks, filters and complex clips draw
   the element into a layer canvas first and blend it back.

## Recording

`record()` runs the render step with canvases that keep their calls instead of drawing. A layer becomes a `Group`
command with its own list. Calls that need pixels (text, images, patterns, masks, filters) mark the list
unsupported. Each call records anew; keep the list while the document doesn't change.

## Filters

Filters run on premultiplied ARGB pixels of the element's layer, in sRGB or linearRGB (`color-interpolation-filters`).
`feGaussianBlur` uses three box blurs above a deviation of 2 pixels and a real kernel below. `feTurbulence`,
`feImage` and the lighting primitives pass their input through.

## Threads

A document has no locks: one thread at a time. The font cache is shared by all documents and locked; system fonts
are read on the first lookup that misses.
