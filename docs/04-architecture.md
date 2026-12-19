# Architecture

## Source layout

```
include/yurba/svg/svg.h     Document, Element, Bitmap
include/yurba/svg/record.h  the recording
include/yurba/svg/draw.h    drawing a recording with YurbaDisplay
src/parser.cpp              markup and CSS into elements; building without markup
src/property.*              attribute values: lengths, paints, transforms, paths
src/layout_state.*          the cascade: presentation attributes, style sheets, inheritance
src/element.*               elements, layout, hit testing, clip paths, masks, markers
src/filter_element.cpp      a <filter> element into steps
src/geometry_element.*      shapes and paths, the outline hit test
src/paint_element.*         gradients and patterns
src/text_element.*          text, <tspan>, <textPath>
src/render_state.*          the state passed down while drawing
src/graphics.*              points, transforms, strokes; Canvas, which records
src/path.cpp                path data, arcs as cubics, flattening
src/color.cpp               CSS colours
src/font_face.cpp           fonts and glyph outlines from DirectWrite
src/image_file.*            embedded images and PNG files with the Windows Imaging Component
src/record.cpp              a recording to bytes and back
src/svg.cpp                 Document, Element, Bitmap, Matrix: the public classes
src/draw/                   yurba-svg-draw: shapes (paths, paints, images), filter (the steps as effects), replay,
                            bitmap (a document in software)
```

## From markup to commands

1. **Parse**: `parser.cpp` builds the element tree and collects `<style>` text. Building from elements makes the
   same tree without the parser.
2. **Style**: style sheets, then `style` attributes, are matched against the tree; presentation attributes come
   below them. Inherited values are resolved per element.
3. **Layout**: lengths, the `viewBox`, `<use>` references and the boxes of every element are computed. Changes mark
   the document for a new layout, which the next recording or query call runs.
4. **Record**: each element draws into a `Canvas` with its transform, and the canvas keeps the calls. Opacity, masks,
   filters and complex clips draw the element into a canvas of its own.

## Recording

A canvas inside another becomes a `Group` command with its own list, a mask or a complex clip an `ApplyMask`, a filter
an `ApplyFilter`, a pattern's tile a list in the paint. Each call records anew; keep the list while the document doesn't change.

## Drawing a recording

`drawList()` replays the commands on a `display::draw::context`:

- Paths, images and pattern tiles are made once and kept in the `cache` fields.
- A mask of one opaque shape (white, if its luminance counts) becomes a clip.
- Any other mask, and every filter, draws its group into an offscreen bitmap of the part that shows, and the steps run
  as effects on it. A group drawn for the second time with the same scale is kept as a bitmap of up to 4 million pixels;
  until then, and above that size, it is drawn at every repaint.
- A pattern's tile is drawn at the size it shows at and repeated by the paint.

`renderToBitmap()` records the document anew and draws it with YurbaDisplay's software device: the `cache` fields of a list
belong to the device that drew it.

## Filters

`filter_element.cpp` turns the primitives into the steps of a `record::Filter`; `src/draw/filter.cpp` turns them
into effects. They run on premultiplied ARGB pixels of the element's layer, in sRGB or linearRGB
(`color-interpolation-filters`). `feTurbulence`, `feImage` and the lighting primitives pass their input through.

## Threads

A document has no locks: one thread at a time. The font cache is shared by all documents and locked; a font of
the system is looked up once, and each glyph's outline is kept with its face.
