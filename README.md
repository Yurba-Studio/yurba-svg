# YurbaSVG

An SVG renderer for C++: it records SVG as vector drawing commands, draws them on the GPU or into a bitmap with
[YurbaDisplay](https://github.com/Yurba-Studio/yurba-display), and builds documents from an element tree you already have

[Documentation](docs/index.md) ⋅ [Getting started](docs/01-start.md) ⋅ [Building](docs/02-building.md) ⋅ [API](docs/03-api.md)

```cpp
#include <yurba/svg/draw.h>
namespace svg = yurba::svg;

auto doc = svg::Document::loadFromFile("icon.svg");
svg::Bitmap bitmap = svg::renderToBitmap(*doc, 256, 256);
bitmap.writeToPng("icon.png");
```

## What it has

- **Rendering**: shapes, paths, strokes with dashes and markers, linear and radial gradients, patterns, clip paths,
  masks, opacity groups, text with system and added fonts, embedded images, `<use>`, `<symbol>`, CSS style sheets and
  selectors.
- **Filters**: `feGaussianBlur`, `feColorMatrix`, `feComponentTransfer`, `feOffset`, `feFlood`, `feBlend`,
  `feComposite`, `feMerge`, `feMorphology`, `feDropShadow`.
- **Recording**: the document as a list of fills, strokes, images, clips, masks, filters and groups with their paths and
  paints, to draw at any scale. The list turns into bytes and back, for another process.
- **Drawing**: `yurba-svg-draw` draws a recording with YurbaDisplay on Direct3D 11, Direct3D 12 or Vulkan, and a document
  into a bitmap in software.
- **Building from elements**: a document made of elements, attributes and text you add one by one, with the same
  cascade as parsed markup.
- **Hosting `<foreignObject>`**: its box, clip path, opacity and blur, so the host draws the content inside.
- **Hit testing**: the element under a point, by the shape's outline.
- **For scripts**: where each element starts in the source text, the box of the fill alone (`getBBox`).

The static library `yurba-svg` and the sources of `yurba-svg-draw` beside it. YurbaSVG started from
[LunaSVG](https://github.com/sammycage/lunasvg) 3.5.0.

## Build and test

```
cmake --preset x64-release
cmake --build --preset x64-release
dist\x64-release\svg_test.exe
```
