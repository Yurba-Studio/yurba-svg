#include "svgelement.h"
#include "svgpaintelement.h"
#include "svggeometryelement.h"
#include "svgtextelement.h"
#include "svgproperty.h"
#include "svglayoutstate.h"
#include "svgrenderstate.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <array>
#include <cstring>
#include <map>
#include <vector>

#include "plutovg.h"

namespace yurba::svg {

ElementID elementid(std::string_view name)
{
    static const struct {
        std::string_view name;
        ElementID value;
    } table[] = {
        {"a", ElementID::G},
        {"circle", ElementID::Circle},
        {"clipPath", ElementID::ClipPath},
        {"defs", ElementID::Defs},
        {"ellipse", ElementID::Ellipse},
        {"feBlend", ElementID::FeBlend},
        {"feColorMatrix", ElementID::FeColorMatrix},
        {"feComponentTransfer", ElementID::FeComponentTransfer},
        {"feComposite", ElementID::FeComposite},
        {"feDropShadow", ElementID::FeDropShadow},
        {"feFlood", ElementID::FeFlood},
        {"feFuncA", ElementID::FeFuncA},
        {"feFuncB", ElementID::FeFuncB},
        {"feFuncG", ElementID::FeFuncG},
        {"feFuncR", ElementID::FeFuncR},
        {"feGaussianBlur", ElementID::FeGaussianBlur},
        {"feMerge", ElementID::FeMerge},
        {"feMergeNode", ElementID::FeMergeNode},
        {"feMorphology", ElementID::FeMorphology},
        {"feOffset", ElementID::FeOffset},
        {"filter", ElementID::Filter},
        {"foreignObject", ElementID::ForeignObject},
        {"g", ElementID::G},
        {"image", ElementID::Image},
        {"line", ElementID::Line},
        {"linearGradient", ElementID::LinearGradient},
        {"marker", ElementID::Marker},
        {"mask", ElementID::Mask},
        {"path", ElementID::Path},
        {"pattern", ElementID::Pattern},
        {"polygon", ElementID::Polygon},
        {"polyline", ElementID::Polyline},
        {"radialGradient", ElementID::RadialGradient},
        {"rect", ElementID::Rect},
        {"stop", ElementID::Stop},
        {"style", ElementID::Style},
        {"svg", ElementID::Svg},
        {"symbol", ElementID::Symbol},
        {"text", ElementID::Text},
        {"textPath", ElementID::TextPath},
        {"tspan", ElementID::Tspan},
        {"use", ElementID::Use}
    };

    auto it = std::lower_bound(table, std::end(table), name, [](const auto& item, const auto& name) { return item.name < name; });
    if(it == std::end(table) || it->name != name)
        return ElementID::Unknown;
    return it->value;
}

SVGTextNode::SVGTextNode(Document* document)
    : SVGNode(document)
{
}

void SVGTextNode::setData(const std::string& data)
{
    rootElement()->setNeedsLayout();
    m_data.assign(data);
}

std::unique_ptr<SVGNode> SVGTextNode::clone(bool deep) const
{
    auto node = std::make_unique<SVGTextNode>(document());
    node->setData(m_data);
    return node;
}

const std::string emptyString;

std::unique_ptr<SVGElement> SVGElement::create(Document* document, ElementID id)
{
    switch(id) {
    case ElementID::Svg:
        return std::make_unique<SVGSVGElement>(document);
    case ElementID::Path:
        return std::make_unique<SVGPathElement>(document);
    case ElementID::G:
        return std::make_unique<SVGGElement>(document);
    case ElementID::Rect:
        return std::make_unique<SVGRectElement>(document);
    case ElementID::Circle:
        return std::make_unique<SVGCircleElement>(document);
    case ElementID::Ellipse:
        return std::make_unique<SVGEllipseElement>(document);
    case ElementID::Line:
        return std::make_unique<SVGLineElement>(document);
    case ElementID::Defs:
        return std::make_unique<SVGDefsElement>(document);
    case ElementID::Polygon:
    case ElementID::Polyline:
        return std::make_unique<SVGPolyElement>(document, id);
    case ElementID::Stop:
        return std::make_unique<SVGStopElement>(document);
    case ElementID::LinearGradient:
        return std::make_unique<SVGLinearGradientElement>(document);
    case ElementID::RadialGradient:
        return std::make_unique<SVGRadialGradientElement>(document);
    case ElementID::Symbol:
        return std::make_unique<SVGSymbolElement>(document);
    case ElementID::Use:
        return std::make_unique<SVGUseElement>(document);
    case ElementID::Pattern:
        return std::make_unique<SVGPatternElement>(document);
    case ElementID::Mask:
        return std::make_unique<SVGMaskElement>(document);
    case ElementID::Filter:
        return std::make_unique<SVGFilterElement>(document);
    case ElementID::ForeignObject:
        return std::make_unique<SVGForeignObjectElement>(document);
    case ElementID::FeBlend:
    case ElementID::FeColorMatrix:
    case ElementID::FeComponentTransfer:
    case ElementID::FeComposite:
    case ElementID::FeDropShadow:
    case ElementID::FeFlood:
    case ElementID::FeGaussianBlur:
    case ElementID::FeMerge:
    case ElementID::FeMergeNode:
    case ElementID::FeMorphology:
    case ElementID::FeOffset:
    case ElementID::FeFuncA:
    case ElementID::FeFuncB:
    case ElementID::FeFuncG:
    case ElementID::FeFuncR:
        return std::make_unique<SVGElement>(document, id);
    case ElementID::ClipPath:
        return std::make_unique<SVGClipPathElement>(document);
    case ElementID::Marker:
        return std::make_unique<SVGMarkerElement>(document);
    case ElementID::Image:
        return std::make_unique<SVGImageElement>(document);
    case ElementID::Style:
        return std::make_unique<SVGStyleElement>(document);
    case ElementID::Text:
        return std::make_unique<SVGTextElement>(document);
    case ElementID::Tspan:
        return std::make_unique<SVGTSpanElement>(document);
    case ElementID::TextPath:
        return std::make_unique<SVGTextPathElement>(document);
    default:
        assert(false);
    }

    return nullptr;
}

SVGElement::SVGElement(Document* document, ElementID id)
    : SVGNode(document)
    , m_id(id)
{
}

bool SVGElement::hasAttribute(std::string_view name) const
{
    auto id = propertyid(name);
    if(id == PropertyID::Unknown)
        return false;
    return hasAttribute(id);
}

const std::string& SVGElement::getAttribute(std::string_view name) const
{
    auto id = propertyid(name);
    if(id == PropertyID::Unknown)
        return emptyString;
    return getAttribute(id);
}

bool SVGElement::setAttribute(std::string_view name, const std::string& value)
{
    auto id = propertyid(name);
    if(id == PropertyID::Unknown)
        return false;
    return setAttribute(0x1000, id, value);
}

const Attribute* SVGElement::findAttribute(PropertyID id) const
{
    for(const auto& attribute : m_attributes) {
        if(id == attribute.id()) {
            return &attribute;
        }
    }

    return nullptr;
}

bool SVGElement::hasAttribute(PropertyID id) const
{
    for(const auto& attribute : m_attributes) {
        if(id == attribute.id()) {
            return true;
        }
    }

    return false;
}

const std::string& SVGElement::getAttribute(PropertyID id) const
{
    for(const auto& attribute : m_attributes) {
        if(id == attribute.id()) {
            return attribute.value();
        }
    }

    return emptyString;
}

bool SVGElement::setAttribute(int specificity, PropertyID id, const std::string& value)
{
    for(auto& attribute : m_attributes) {
        if(id == attribute.id()) {
            if(specificity < attribute.specificity())
                return false;
            parseAttribute(id, value);
            attribute = Attribute(specificity, id, value);
            return true;
        }
    }

    parseAttribute(id, value);
    m_attributes.emplace_front(specificity, id, value);
    return true;
}

void SVGElement::setAttributes(const AttributeList& attributes)
{
    for(const auto& attribute : attributes) {
        setAttribute(attribute);
    }
}

bool SVGElement::setAttribute(const Attribute& attribute)
{
    return setAttribute(attribute.specificity(), attribute.id(), attribute.value());
}

void SVGElement::parseAttribute(PropertyID id, const std::string& value)
{
    rootElement()->setNeedsLayout();
    if(auto property = getProperty(id)) {
        property->parse(value);
    }
}

SVGElement* SVGElement::previousElement() const
{
    auto parent = parentElement();
    if(parent == nullptr)
        return nullptr;
    const auto& children = parent->children();
    auto it = children.begin();
    auto end = children.end();
    SVGElement* element = nullptr;
    for(; it != end; ++it) {
        SVGNode* node = &**it;
        if(node->isTextNode())
            continue;
        if(node == this)
            return element;
        element = static_cast<SVGElement*>(node);
    }

    return nullptr;
}

SVGElement* SVGElement::nextElement() const
{
    auto parent = parentElement();
    if(parent == nullptr)
        return nullptr;
    const auto& children = parent->children();
    auto it = children.rbegin();
    auto end = children.rend();
    SVGElement* element = nullptr;
    for(; it != end; ++it) {
        SVGNode* node = &**it;
        if(node->isTextNode())
            continue;
        if(node == this)
            return element;
        element = static_cast<SVGElement*>(node);
    }

    return nullptr;
}

SVGNode* SVGElement::addChild(std::unique_ptr<SVGNode> child)
{
    child->setParentElement(this);
    m_children.push_back(std::move(child));
    return &*m_children.back();
}

SVGNode* SVGElement::firstChild() const
{
    if(m_children.empty())
        return nullptr;
    return &*m_children.front();
}

SVGNode* SVGElement::lastChild() const
{
    if(m_children.empty())
        return nullptr;
    return &*m_children.back();
}

Rect SVGElement::fillBoundingBox() const
{
    auto fillBoundingBox = Rect::Invalid;
    for(const auto& child : m_children) {
        if(auto element = toSVGElement(child); element && !element->isHiddenElement()) {
            fillBoundingBox.unite(element->localTransform().mapRect(element->fillBoundingBox()));
        }
    }

    if(!fillBoundingBox.isValid())
        fillBoundingBox = Rect::Empty;
    return fillBoundingBox;
}

Rect SVGElement::strokeBoundingBox() const
{
    auto strokeBoundingBox = Rect::Invalid;
    for(const auto& child : m_children) {
        if(auto element = toSVGElement(child); element && !element->isHiddenElement()) {
            strokeBoundingBox.unite(element->localTransform().mapRect(element->strokeBoundingBox()));
        }
    }

    if(!strokeBoundingBox.isValid())
        strokeBoundingBox = Rect::Empty;
    return strokeBoundingBox;
}

Rect SVGElement::paintBoundingBox() const
{
    if(m_paintBoundingBox.isValid())
        return m_paintBoundingBox;
    m_paintBoundingBox = Rect::Empty;
    m_paintBoundingBox = strokeBoundingBox();
    assert(m_paintBoundingBox.isValid());
    if(m_clipper) m_paintBoundingBox.intersect(m_clipper->clipBoundingBox(this));
    if(m_masker) m_paintBoundingBox.intersect(m_masker->maskBoundingBox(this));
    return m_paintBoundingBox;
}

SVGMarkerElement* SVGElement::getMarker(std::string_view id) const
{
    auto element = rootElement()->getElementById(id);
    if(element && element->id() == ElementID::Marker)
        return static_cast<SVGMarkerElement*>(element);
    return nullptr;
}

SVGClipPathElement* SVGElement::getClipper(std::string_view id) const
{
    auto element = rootElement()->getElementById(id);
    if(element && element->id() == ElementID::ClipPath)
        return static_cast<SVGClipPathElement*>(element);
    return nullptr;
}

SVGMaskElement* SVGElement::getMasker(std::string_view id) const
{
    auto element = rootElement()->getElementById(id);
    if(element && element->id() == ElementID::Mask)
        return static_cast<SVGMaskElement*>(element);
    return nullptr;
}

SVGFilterElement* SVGElement::getFilter(std::string_view id) const
{
    auto element = rootElement()->getElementById(id);
    if(element && element->id() == ElementID::Filter)
        return static_cast<SVGFilterElement*>(element);
    return nullptr;
}

SVGPaintElement* SVGElement::getPainter(std::string_view id) const
{
    auto element = rootElement()->getElementById(id);
    if(element && element->isPaintElement())
        return static_cast<SVGPaintElement*>(element);
    return nullptr;
}

SVGElement* SVGElement::elementFromPoint(float x, float y)
{
    auto it = m_children.rbegin();
    auto end = m_children.rend();
    for(; it != end; ++it) {
        auto child = toSVGElement(*it);
        if(child && !child->isHiddenElement()) {
            if(auto element = child->elementFromPoint(x, y)) {
                return element;
            }
        }
    }

    if(isPointableElement()) {
        auto transform = localTransform();
        for(auto parent = parentElement(); parent; parent = parent->parentElement())
            transform.postMultiply(parent->localTransform());
        // by outline, not by bounding box
        if(isGeometryElement()) {
            auto scale = std::max(std::max(std::fabs(transform.xScale()), std::fabs(transform.yScale())), 1e-6f);
            auto point = transform.inverse().mapPoint(x, y);
            if(static_cast<const SVGGeometryElement*>(this)->containsPoint(point.x, point.y, m_pointer_events, 0.5f / scale))
                return this;
            return nullptr;
        }
        auto bbox = transform.mapRect(paintBoundingBox());
        if(bbox.contains(x, y)) {
            return this;
        }
    }

    return nullptr;
}

void SVGElement::addProperty(SVGProperty& value)
{
    m_properties.push_front(&value);
}

SVGProperty* SVGElement::getProperty(PropertyID id) const
{
    for(auto property : m_properties) {
        if(id == property->id()) {
            return property;
        }
    }

    return nullptr;
}

Size SVGElement::currentViewportSize() const
{
    auto parent = parentElement();
    if(parent == nullptr) {
        auto element = static_cast<const SVGSVGElement*>(this);
        const auto& viewBox = element->viewBox();
        if(viewBox.value().isValid())
            return viewBox.value().size();
        return Size(300, 150);
    }

    if(parent->id() == ElementID::Svg) {
        auto element = static_cast<const SVGSVGElement*>(parent);
        const auto& viewBox = element->viewBox();
        if(viewBox.value().isValid())
            return viewBox.value().size();
        LengthContext lengthContext(element);
        auto width = lengthContext.valueForLength(element->width());
        auto height = lengthContext.valueForLength(element->height());
        return Size(width, height);
    }

    return parent->currentViewportSize();
}

void SVGElement::cloneChildren(SVGElement* parentElement) const
{
    for(const auto& child : m_children) {
        parentElement->addChild(child->clone(true));
    }
}

std::unique_ptr<SVGNode> SVGElement::clone(bool deep) const
{
    auto element = SVGElement::create(document(), m_id);
    element->setAttributes(m_attributes);
    if(deep) { cloneChildren(element.get()); }
    return element;
}

void SVGElement::build()
{
    for(const auto& child : m_children) {
        if(auto element = toSVGElement(child)) {
            element->build();
        }
    }
}

void SVGElement::layoutElement(const SVGLayoutState& state)
{
    m_paintBoundingBox = Rect::Invalid;
    m_clipper = getClipper(state.clip_path());
    m_masker = getMasker(state.mask());
    m_filter = getFilter(state.filter());
    m_opacity = state.opacity();

    m_font_size = state.font_size();
    m_display = state.display();
    m_overflow = state.overflow();
    m_visibility = state.visibility();
    m_pointer_events = state.pointer_events();
}

void SVGElement::layoutChildren(SVGLayoutState& state)
{
    for(const auto& child : m_children) {
        if(auto element = toSVGElement(child)) {
            element->layout(state);
        }
    }
}

void SVGElement::layout(SVGLayoutState& state)
{
    SVGLayoutState newState(state, this);
    layoutElement(newState);
    layoutChildren(newState);
}

void SVGElement::renderChildren(SVGRenderState& state) const
{
    for(const auto& child : m_children) {
        if(auto element = toSVGElement(child)) {
            element->render(state);
        }
    }
}

void SVGElement::render(SVGRenderState& state) const
{
}

bool SVGElement::isHiddenElement() const
{
    if(isDisplayNone() || m_skipped)
        return true;
    switch(m_id) {
    case ElementID::Defs:
    case ElementID::Symbol:
    case ElementID::Marker:
    case ElementID::ClipPath:
    case ElementID::Mask:
    case ElementID::LinearGradient:
    case ElementID::RadialGradient:
    case ElementID::Pattern:
    case ElementID::Stop:
        return true;
    default:
        return false;
    }
}

bool SVGElement::isPointableElement() const
{
    // fully transparent elements are still hit
    if(m_pointer_events != PointerEvents::None
        && m_visibility != Visibility::Hidden
        && m_display != Display::None) {
        switch(m_id) {
        case ElementID::Line:
        case ElementID::Rect:
        case ElementID::Ellipse:
        case ElementID::Circle:
        case ElementID::Polyline:
        case ElementID::Polygon:
        case ElementID::Path:
        case ElementID::Text:
        case ElementID::Image:
            return true;
        default:
            break;
        }
    }

    return false;
}

SVGStyleElement::SVGStyleElement(Document* document)
    : SVGElement(document, ElementID::Style)
{
}

SVGFitToViewBox::SVGFitToViewBox(SVGElement* element)
    : m_viewBox(PropertyID::ViewBox)
    , m_preserveAspectRatio(PropertyID::PreserveAspectRatio)
{
    element->addProperty(m_viewBox);
    element->addProperty(m_preserveAspectRatio);
}

Transform SVGFitToViewBox::viewBoxToViewTransform(const Size& viewportSize) const
{
    const auto& viewBoxRect = m_viewBox.value();
    if(viewBoxRect.isEmpty() || viewportSize.isEmpty())
        return Transform::Identity;
    return m_preserveAspectRatio.getTransform(viewBoxRect, viewportSize);
}

Rect SVGFitToViewBox::getClipRect(const Size& viewportSize) const
{
    const auto& viewBoxRect = m_viewBox.value();
    if(viewBoxRect.isEmpty() || viewportSize.isEmpty())
        return Rect(0, 0, viewportSize.w, viewportSize.h);
    return m_preserveAspectRatio.getClipRect(viewBoxRect, viewportSize);
}

SVGURIReference::SVGURIReference(SVGElement* element)
    : m_href(PropertyID::Href)
{
    element->addProperty(m_href);
}

SVGElement* SVGURIReference::getTargetElement(const Document* document) const
{
    std::string_view value(m_href.value());
    if(value.empty() || value.front() != '#')
        return nullptr;
    return document->rootElement()->getElementById(value.substr(1));
}

bool SVGPaintServer::applyPaint(SVGRenderState& state) const
{
    if(!isRenderable())
        return false;
    if(m_element) return m_element->applyPaint(state, m_opacity);
    state->setColor(m_color.colorWithAlpha(m_opacity));
    return true;
}

SVGGraphicsElement::SVGGraphicsElement(Document* document, ElementID id)
    : SVGElement(document, id)
    , m_transform(PropertyID::Transform)
{
    addProperty(m_transform);
}

SVGPaintServer SVGGraphicsElement::getPaintServer(const Paint& paint, float opacity) const
{
    if(paint.isNone())
        return SVGPaintServer();
    if(auto element = getPainter(paint.id()))
        return SVGPaintServer(element, paint.color(), opacity);
    return SVGPaintServer(nullptr, paint.color(), opacity);
}

StrokeData SVGGraphicsElement::getStrokeData(const SVGLayoutState& state) const
{
    LengthContext lengthContext(this);
    StrokeData strokeData(lengthContext.valueForLength(state.stroke_width(), LengthDirection::Diagonal));
    strokeData.setMiterLimit(state.stroke_miterlimit());
    strokeData.setLineCap(state.stroke_linecap());
    strokeData.setLineJoin(state.stroke_linejoin());
    strokeData.setDashOffset(lengthContext.valueForLength(state.stroke_dashoffset(), LengthDirection::Diagonal));

    DashArray dashArray;
    for(const auto& dash : state.stroke_dasharray())
        dashArray.push_back(lengthContext.valueForLength(dash, LengthDirection::Diagonal));
    strokeData.setDashArray(std::move(dashArray));
    return strokeData;
}

SVGSVGElement::SVGSVGElement(Document* document)
    : SVGGraphicsElement(document, ElementID::Svg)
    , SVGFitToViewBox(this)
    , m_x(PropertyID::X, LengthDirection::Horizontal, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_y(PropertyID::Y, LengthDirection::Vertical, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_width(PropertyID::Width, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 100.f, LengthUnits::Percent)
    , m_height(PropertyID::Height, LengthDirection::Vertical, LengthNegativeMode::Forbid, 100.f, LengthUnits::Percent)
{
    addProperty(m_x);
    addProperty(m_y);
    addProperty(m_width);
    addProperty(m_height);
}

Transform SVGSVGElement::localTransform() const
{
    LengthContext lengthContext(this);
    const Rect viewportRect = {
        lengthContext.valueForLength(m_x),
        lengthContext.valueForLength(m_y),
        lengthContext.valueForLength(m_width),
        lengthContext.valueForLength(m_height)
    };

    if(isRootElement())
        return viewBoxToViewTransform(viewportRect.size());
    return SVGGraphicsElement::localTransform() * Transform::translated(viewportRect.x, viewportRect.y) * viewBoxToViewTransform(viewportRect.size());
}

void SVGSVGElement::render(SVGRenderState& state) const
{
    if(isDisplayNone())
        return;
    LengthContext lengthContext(this);
    const Size viewportSize = {
        lengthContext.valueForLength(m_width),
        lengthContext.valueForLength(m_height)
    };

    if(viewportSize.isEmpty())
        return;
    SVGBlendInfo blendInfo(this);
    SVGRenderState newState(this, state, localTransform());
    newState.beginGroup(blendInfo);
    if(isOverflowHidden())
        newState->clipRect(getClipRect(viewportSize), FillRule::NonZero, newState.currentTransform());
    renderChildren(newState);
    newState.endGroup(blendInfo);
}

SVGRootElement::SVGRootElement(Document* document)
    : SVGSVGElement(document)
{
}

SVGRootElement* SVGRootElement::layoutIfNeeded()
{
    if(needsLayout())
        forceLayout();
    return this;
}

SVGElement* SVGRootElement::getElementById(std::string_view id) const
{
    auto it = m_idCache.find(id);
    if(it == m_idCache.end())
        return nullptr;
    return it->second;
}

void SVGRootElement::addElementById(const std::string& id, SVGElement* element)
{
    m_idCache.emplace(id, element);
}

void SVGRootElement::layout(SVGLayoutState& state)
{
    SVGSVGElement::layout(state);

    LengthContext lengthContext(this);
    if(!width().isPercent()) {
        m_intrinsicWidth = lengthContext.valueForLength(width());
    } else {
        m_intrinsicWidth = 0.f;
    }

    if(!height().isPercent()) {
        m_intrinsicHeight = lengthContext.valueForLength(height());
    } else {
        m_intrinsicHeight = 0.f;
    }

    const auto& viewBoxRect = viewBox().value();
    if(!viewBoxRect.isEmpty() && (!m_intrinsicWidth || !m_intrinsicHeight)) {
        auto intrinsicRatio = viewBoxRect.w / viewBoxRect.h;
        if(!m_intrinsicWidth && m_intrinsicHeight)
            m_intrinsicWidth = m_intrinsicHeight * intrinsicRatio;
        else if(m_intrinsicWidth && !m_intrinsicHeight) {
            m_intrinsicHeight = m_intrinsicWidth / intrinsicRatio;
        }
    }

    if(viewBoxRect.isValid() && (!m_intrinsicWidth || !m_intrinsicHeight)) {
        m_intrinsicWidth = viewBoxRect.w;
        m_intrinsicHeight = viewBoxRect.h;
    }

    if(!m_intrinsicWidth || !m_intrinsicHeight) {
        auto boundingBox = paintBoundingBox();
        if(!m_intrinsicWidth)
            m_intrinsicWidth = boundingBox.right();
        if(!m_intrinsicHeight) {
            m_intrinsicHeight = boundingBox.bottom();
        }
    }
}

void SVGRootElement::forceLayout()
{
    SVGLayoutState state;
    layout(state);
}

SVGUseElement::SVGUseElement(Document* document)
    : SVGGraphicsElement(document, ElementID::Use)
    , SVGURIReference(this)
    , m_x(PropertyID::X, LengthDirection::Horizontal, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_y(PropertyID::Y, LengthDirection::Vertical, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_width(PropertyID::Width, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 100.f, LengthUnits::Percent)
    , m_height(PropertyID::Height, LengthDirection::Vertical, LengthNegativeMode::Forbid, 100.f, LengthUnits::Percent)
{
    addProperty(m_x);
    addProperty(m_y);
    addProperty(m_width);
    addProperty(m_height);
}

Transform SVGUseElement::localTransform() const
{
    LengthContext lengthContext(this);
    const Point translation = {
        lengthContext.valueForLength(m_x),
        lengthContext.valueForLength(m_y)
    };

    return SVGGraphicsElement::localTransform() * Transform::translated(translation.x, translation.y);
}

void SVGUseElement::render(SVGRenderState& state) const
{
    if(isDisplayNone())
        return;
    SVGBlendInfo blendInfo(this);
    SVGRenderState newState(this, state, localTransform());
    newState.beginGroup(blendInfo);
    renderChildren(newState);
    newState.endGroup(blendInfo);
}

void SVGUseElement::build()
{
    if(auto targetElement = getTargetElement(document())) {
        if(auto newElement = cloneTargetElement(targetElement)) {
            addChild(std::move(newElement));
        }
    }

    SVGGraphicsElement::build();
}

inline bool isDisallowedElement(const SVGElement* element)
{
    switch(element->id()) {
    case ElementID::Circle:
    case ElementID::Ellipse:
    case ElementID::G:
    case ElementID::Image:
    case ElementID::Line:
    case ElementID::Path:
    case ElementID::Polygon:
    case ElementID::Polyline:
    case ElementID::Rect:
    case ElementID::Svg:
    case ElementID::Symbol:
    case ElementID::Text:
    case ElementID::Tspan:
    case ElementID::Use:
        return false;
    default:
        return true;
    }
}

std::unique_ptr<SVGElement> SVGUseElement::cloneTargetElement(SVGElement* targetElement)
{
    if(targetElement == this || isDisallowedElement(targetElement))
        return nullptr;
    const auto& idAttr = targetElement->getAttribute(PropertyID::Id);
    auto parent = parentElement();
    while(parent) {
        auto attribute = parent->findAttribute(PropertyID::Id);
        if(attribute && idAttr == attribute->value())
            return nullptr;
        parent = parent->parentElement();
    }

    auto tagId = targetElement->id();
    if(tagId == ElementID::Symbol) {
        tagId = ElementID::Svg;
    }

    auto newElement = SVGElement::create(document(), tagId);
    newElement->setAttributes(targetElement->attributes());
    if(newElement->id() == ElementID::Svg) {
        for(const auto& attribute : attributes()) {
            if(attribute.id() == PropertyID::Width || attribute.id() == PropertyID::Height) {
                newElement->setAttribute(attribute);
            }
        }
    }

    if(newElement->id() != ElementID::Use)
        targetElement->cloneChildren(newElement.get());
    return newElement;
}

SVGForeignObjectElement::SVGForeignObjectElement(Document* document)
    : SVGGraphicsElement(document, ElementID::ForeignObject)
    , m_x(PropertyID::X, LengthDirection::Horizontal, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_y(PropertyID::Y, LengthDirection::Vertical, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_width(PropertyID::Width, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 0.f, LengthUnits::None)
    , m_height(PropertyID::Height, LengthDirection::Vertical, LengthNegativeMode::Forbid, 0.f, LengthUnits::None)
{
    addProperty(m_x);
    addProperty(m_y);
    addProperty(m_width);
    addProperty(m_height);
}

Rect SVGForeignObjectElement::fillBoundingBox() const
{
    LengthContext lengthContext(this);
    return Rect(lengthContext.valueForLength(m_x), lengthContext.valueForLength(m_y),
                lengthContext.valueForLength(m_width), lengthContext.valueForLength(m_height));
}

SVGImageElement::SVGImageElement(Document* document)
    : SVGGraphicsElement(document, ElementID::Image)
    , m_x(PropertyID::X, LengthDirection::Horizontal, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_y(PropertyID::Y, LengthDirection::Vertical, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_width(PropertyID::Width, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 100.f, LengthUnits::Percent)
    , m_height(PropertyID::Height, LengthDirection::Vertical, LengthNegativeMode::Forbid, 100.f, LengthUnits::Percent)
    , m_preserveAspectRatio(PropertyID::PreserveAspectRatio)
{
    addProperty(m_x);
    addProperty(m_y);
    addProperty(m_width);
    addProperty(m_height);
    addProperty(m_preserveAspectRatio);
}

Rect SVGImageElement::fillBoundingBox() const
{
    LengthContext lengthContext(this);
    const Rect viewportRect = {
        lengthContext.valueForLength(m_x),
        lengthContext.valueForLength(m_y),
        lengthContext.valueForLength(m_width),
        lengthContext.valueForLength(m_height)
    };

    return viewportRect;
}

Rect SVGImageElement::strokeBoundingBox() const
{
    return fillBoundingBox();
}

void SVGImageElement::render(SVGRenderState& state) const
{
    if(m_image.isNull() || isDisplayNone() || isVisibilityHidden())
        return;
    Rect dstRect(fillBoundingBox());
    Rect srcRect(0, 0, m_image.width(), m_image.height());
    if(dstRect.isEmpty() || srcRect.isEmpty())
        return;
    m_preserveAspectRatio.transformRect(dstRect, srcRect);

    SVGBlendInfo blendInfo(this);
    SVGRenderState newState(this, state, localTransform());
    newState.beginGroup(blendInfo);
    newState->drawImage(m_image, dstRect, srcRect, newState.currentTransform());
    newState.endGroup(blendInfo);
}

static Bitmap loadImageResource(const std::string& href)
{
    if(href.compare(0, 5, "data:") == 0) {
        std::string_view input(href);
        auto index = input.find(',', 5);
        if(index == std::string_view::npos)
            return Bitmap();
        input.remove_prefix(index + 1);
        return plutovg_surface_load_from_image_base64(input.data(), input.length());
    }

#ifdef YURBA_SVG_DISABLE_EXTERNAL_RESOURCES
    return Bitmap();
#else
    return plutovg_surface_load_from_image_file(href.data());
#endif
}

void SVGImageElement::parseAttribute(PropertyID id, const std::string& value)
{
    if(id == PropertyID::Href) {
        m_image = loadImageResource(value);
    } else {
        SVGGraphicsElement::parseAttribute(id, value);
    }
}

SVGSymbolElement::SVGSymbolElement(Document* document)
    : SVGGraphicsElement(document, ElementID::Symbol)
    , SVGFitToViewBox(this)
{
}

SVGGElement::SVGGElement(Document* document)
    : SVGGraphicsElement(document, ElementID::G)
{
}

void SVGGElement::render(SVGRenderState& state) const
{
    if(isDisplayNone())
        return;
    SVGBlendInfo blendInfo(this);
    SVGRenderState newState(this, state, localTransform());
    newState.beginGroup(blendInfo);
    renderChildren(newState);
    newState.endGroup(blendInfo);
}

SVGDefsElement::SVGDefsElement(Document* document)
    : SVGGraphicsElement(document, ElementID::Defs)
{
}

SVGMarkerElement::SVGMarkerElement(Document* document)
    : SVGElement(document, ElementID::Marker)
    , SVGFitToViewBox(this)
    , m_refX(PropertyID::RefX, LengthDirection::Horizontal, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_refY(PropertyID::RefY, LengthDirection::Vertical, LengthNegativeMode::Allow, 0.f, LengthUnits::None)
    , m_markerWidth(PropertyID::MarkerWidth, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 3.f, LengthUnits::None)
    , m_markerHeight(PropertyID::MarkerHeight, LengthDirection::Vertical, LengthNegativeMode::Forbid, 3.f, LengthUnits::None)
    , m_markerUnits(PropertyID::MarkerUnits, MarkerUnits::StrokeWidth)
    , m_orient(PropertyID::Orient)
{
    addProperty(m_refX);
    addProperty(m_refY);
    addProperty(m_markerWidth);
    addProperty(m_markerHeight);
    addProperty(m_markerUnits);
    addProperty(m_orient);
}

Point SVGMarkerElement::refPoint() const
{
    LengthContext lengthContext(this);
    const Point refPoint = {
        lengthContext.valueForLength(m_refX),
        lengthContext.valueForLength(m_refY)
    };

    return refPoint;
}

Size SVGMarkerElement::markerSize() const
{
    LengthContext lengthContext(this);
    const Size markerSize = {
        lengthContext.valueForLength(m_markerWidth),
        lengthContext.valueForLength(m_markerHeight)
    };

    return markerSize;
}

Transform SVGMarkerElement::markerTransform(const Point& origin, float angle, float strokeWidth) const
{
    auto transform = Transform::translated(origin.x, origin.y);
    if(m_orient.orientType() == SVGAngle::OrientType::Angle) {
        transform.rotate(m_orient.value());
    } else {
        transform.rotate(angle);
    }

    auto viewTransform = viewBoxToViewTransform(markerSize());
    auto refOrigin = viewTransform.mapPoint(refPoint());
    if(m_markerUnits.value() == MarkerUnits::StrokeWidth)
        transform.scale(strokeWidth, strokeWidth);
    transform.translate(-refOrigin.x, -refOrigin.y);
    return transform * viewTransform;
}

Rect SVGMarkerElement::markerBoundingBox(const Point& origin, float angle, float strokeWidth) const
{
    return markerTransform(origin, angle, strokeWidth).mapRect(paintBoundingBox());
}

void SVGMarkerElement::renderMarker(SVGRenderState& state, const Point& origin, float angle, float strokeWidth) const
{
    if(state.hasCycleReference(this))
        return;
    SVGBlendInfo blendInfo(this);
    SVGRenderState newState(this, state, markerTransform(origin, angle, strokeWidth));
    newState.beginGroup(blendInfo);
    if(isOverflowHidden())
        newState->clipRect(getClipRect(markerSize()), FillRule::NonZero, newState.currentTransform());
    renderChildren(newState);
    newState.endGroup(blendInfo);
}

Transform SVGMarkerElement::localTransform() const
{
    return viewBoxToViewTransform(markerSize());
}

SVGClipPathElement::SVGClipPathElement(Document* document)
    : SVGGraphicsElement(document, ElementID::ClipPath)
    , m_clipPathUnits(PropertyID::ClipPathUnits, Units::UserSpaceOnUse)
{
    addProperty(m_clipPathUnits);
}

Rect SVGClipPathElement::clipBoundingBox(const SVGElement* element) const
{
    auto clipBoundingBox = paintBoundingBox();
    if(m_clipPathUnits.value() == Units::ObjectBoundingBox) {
        auto bbox = element->fillBoundingBox();
        clipBoundingBox.x = clipBoundingBox.x * bbox.w + bbox.x;
        clipBoundingBox.y = clipBoundingBox.y * bbox.h + bbox.y;
        clipBoundingBox.w = clipBoundingBox.w * bbox.w;
        clipBoundingBox.h = clipBoundingBox.h * bbox.h;
    }

    return localTransform().mapRect(clipBoundingBox);
}

void SVGClipPathElement::applyClipMask(SVGRenderState& state) const
{
    if(state.hasCycleReference(this))
        return;
    auto maskImage = Canvas::create(state.currentTransform().mapRect(state.paintBoundingBox()));
    auto currentTransform = state.currentTransform() * localTransform();
    if(m_clipPathUnits.value() == Units::ObjectBoundingBox) {
        auto bbox = state.fillBoundingBox();
        currentTransform.translate(bbox.x, bbox.y);
        currentTransform.scale(bbox.w, bbox.h);
    }

    SVGRenderState newState(this, &state, currentTransform, SVGRenderMode::Clipping, maskImage);
    renderChildren(newState);
    if(clipper()) {
        clipper()->applyClipMask(newState);
    }

    state->blendCanvas(*maskImage, BlendMode::Dst_In, 1.f);
}

inline const SVGGeometryElement* toSVGGeometryElement(const SVGNode* node)
{
    if(node && node->isGeometryElement())
        return static_cast<const SVGGeometryElement*>(node);
    return nullptr;
}

void SVGClipPathElement::applyClipPath(SVGRenderState& state) const
{
    auto currentTransform = state.currentTransform() * localTransform();
    if(m_clipPathUnits.value() == Units::ObjectBoundingBox) {
        auto bbox = state.fillBoundingBox();
        currentTransform.translate(bbox.x, bbox.y);
        currentTransform.scale(bbox.w, bbox.h);
    }

    for(const auto& child : children()) {
        auto element = toSVGElement(child);
        if(element == nullptr || element->isDisplayNone())
            continue;
        Transform clipTransform(currentTransform);
        auto shapeElement = toSVGGeometryElement(element);
        if(shapeElement == nullptr) {
            if(element->id() != ElementID::Use)
                continue;
            clipTransform.multiply(element->localTransform());
            shapeElement = toSVGGeometryElement(element->firstChild());
        }

        if(shapeElement == nullptr || !shapeElement->isRenderable())
            continue;
        state->clipPath(shapeElement->path(), shapeElement->clip_rule(), clipTransform * shapeElement->localTransform());
        return;
    }

    state->clipRect(Rect::Empty, FillRule::NonZero, Transform::Identity);
}

bool SVGClipPathElement::requiresMasking() const
{
    if(clipper())
        return true;
    const SVGGeometryElement* prevShapeElement = nullptr;
    for(const auto& child : children()) {
        auto element = toSVGElement(child);
        if(element == nullptr || element->isDisplayNone())
            continue;
        auto shapeElement = toSVGGeometryElement(element);
        if(shapeElement == nullptr) {
            if(element->isTextPositioningElement())
                return true;
            if(element->id() != ElementID::Use)
                continue;
            if(element->clipper())
                return true;
            shapeElement = toSVGGeometryElement(element->firstChild());
        }

        if(shapeElement == nullptr || !shapeElement->isRenderable())
            continue;
        if(prevShapeElement || shapeElement->clipper())
            return true;
        prevShapeElement = shapeElement;
    }

    return false;
}

SVGMaskElement::SVGMaskElement(Document* document)
    : SVGElement(document, ElementID::Mask)
    , m_x(PropertyID::X, LengthDirection::Horizontal, LengthNegativeMode::Allow, -10.f, LengthUnits::Percent)
    , m_y(PropertyID::Y, LengthDirection::Vertical, LengthNegativeMode::Allow, -10.f, LengthUnits::Percent)
    , m_width(PropertyID::Width, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 120.f, LengthUnits::Percent)
    , m_height(PropertyID::Height, LengthDirection::Vertical, LengthNegativeMode::Forbid, 120.f, LengthUnits::Percent)
    , m_maskUnits(PropertyID::MaskUnits, Units::ObjectBoundingBox)
    , m_maskContentUnits(PropertyID::MaskContentUnits, Units::UserSpaceOnUse)
{
    addProperty(m_x);
    addProperty(m_y);
    addProperty(m_width);
    addProperty(m_height);
    addProperty(m_maskUnits);
    addProperty(m_maskContentUnits);
}

Rect SVGMaskElement::maskRect(const SVGElement* element) const
{
    LengthContext lengthContext(this, m_maskUnits.value());
    Rect maskRect = {
        lengthContext.valueForLength(m_x),
        lengthContext.valueForLength(m_y),
        lengthContext.valueForLength(m_width),
        lengthContext.valueForLength(m_height)
    };

    if(m_maskUnits.value() == Units::ObjectBoundingBox) {
        auto bbox = element->fillBoundingBox();
        maskRect.x = maskRect.x * bbox.w + bbox.x;
        maskRect.y = maskRect.y * bbox.h + bbox.y;
        maskRect.w = maskRect.w * bbox.w;
        maskRect.h = maskRect.h * bbox.h;
    }

    return maskRect;
}

Rect SVGMaskElement::maskBoundingBox(const SVGElement* element) const
{
    auto maskBoundingBox = paintBoundingBox();
    if(m_maskContentUnits.value() == Units::ObjectBoundingBox) {
        auto bbox = element->fillBoundingBox();
        maskBoundingBox.x = maskBoundingBox.x * bbox.w + bbox.x;
        maskBoundingBox.y = maskBoundingBox.y * bbox.h + bbox.y;
        maskBoundingBox.w = maskBoundingBox.w * bbox.w;
        maskBoundingBox.h = maskBoundingBox.h * bbox.h;
    }

    return maskBoundingBox.intersected(maskRect(element));
}

void SVGMaskElement::applyMask(SVGRenderState& state) const
{
    if(state.hasCycleReference(this))
        return;
    auto maskImage = Canvas::create(state.currentTransform().mapRect(state.paintBoundingBox()));
    maskImage->clipRect(maskRect(state.element()), FillRule::NonZero, state.currentTransform());

    auto currentTransform = state.currentTransform();
    if(m_maskContentUnits.value() == Units::ObjectBoundingBox) {
        auto bbox = state.fillBoundingBox();
        currentTransform.translate(bbox.x, bbox.y);
        currentTransform.scale(bbox.w, bbox.h);
    }

    SVGRenderState newState(this, &state, currentTransform, SVGRenderMode::Painting, maskImage);
    renderChildren(newState);
    if(clipper())
        clipper()->applyClipMask(newState);
    if(masker()) {
        masker()->applyMask(newState);
    }

    if(m_mask_type == MaskType::Luminance)
        maskImage->convertToLuminanceMask();
    state->blendCanvas(*maskImage, BlendMode::Dst_In, 1.f);
}

SVGFilterElement::SVGFilterElement(Document* document)
    : SVGElement(document, ElementID::Filter)
    , m_x(PropertyID::X, LengthDirection::Horizontal, LengthNegativeMode::Allow, -10.f, LengthUnits::Percent)
    , m_y(PropertyID::Y, LengthDirection::Vertical, LengthNegativeMode::Allow, -10.f, LengthUnits::Percent)
    , m_width(PropertyID::Width, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 120.f, LengthUnits::Percent)
    , m_height(PropertyID::Height, LengthDirection::Vertical, LengthNegativeMode::Forbid, 120.f, LengthUnits::Percent)
    , m_filterUnits(PropertyID::FilterUnits, Units::ObjectBoundingBox)
{
    addProperty(m_x);
    addProperty(m_y);
    addProperty(m_width);
    addProperty(m_height);
    addProperty(m_filterUnits);
}

Rect SVGFilterElement::filterRegion(const SVGElement* element) const
{
    LengthContext lengthContext(this, m_filterUnits.value());
    Rect region = {
        lengthContext.valueForLength(m_x),
        lengthContext.valueForLength(m_y),
        lengthContext.valueForLength(m_width),
        lengthContext.valueForLength(m_height)
    };

    if(m_filterUnits.value() == Units::ObjectBoundingBox) {
        auto bbox = element->fillBoundingBox();
        region.x = region.x * bbox.w + bbox.x;
        region.y = region.y * bbox.h + bbox.y;
        region.w = region.w * bbox.w;
        region.h = region.h * bbox.h;
    }

    return region;
}

static std::vector<float> parseNumbers(const std::string& text)
{
    std::vector<float> numbers;
    const char* at = text.c_str();
    for(;;) {
        while(*at == ' ' || *at == ',' || *at == '\t' || *at == '\n' || *at == '\r')
            ++at;
        char* end = nullptr;
        float value = std::strtof(at, &end);
        if(end == at)
            break;
        numbers.push_back(value);
        at = end;
    }
    return numbers;
}

static float numberAttribute(const SVGElement* element, PropertyID id, float fallback)
{
    if(!element->hasAttribute(id))
        return fallback;
    auto numbers = parseNumbers(element->getAttribute(id));
    return numbers.empty() ? fallback : numbers.front();
}

static void transferTable(const SVGElement* func, uint8_t* table)
{
    const auto& type = func->getAttribute(PropertyID::Type);
    std::vector<float> values = parseNumbers(func->getAttribute(PropertyID::TableValues));
    float slope = numberAttribute(func, PropertyID::Slope, 1.f);
    float intercept = numberAttribute(func, PropertyID::Intercept, 0.f);
    float amplitude = numberAttribute(func, PropertyID::Amplitude, 1.f);
    float exponent = numberAttribute(func, PropertyID::Exponent, 1.f);
    float offset = numberAttribute(func, PropertyID::Offset, 0.f);
    for(int i = 0; i < 256; ++i) {
        float c = i / 255.f;
        float v = c;
        if(type == "table" && !values.empty()) {
            int n = static_cast<int>(values.size()) - 1;
            if(n == 0 || i == 255) {
                v = values.back();
            } else {
                int k = static_cast<int>(c * n);
                v = values[k] + (c * n - k) * (values[k + 1] - values[k]);
            }
        } else if(type == "discrete" && !values.empty()) {
            int n = static_cast<int>(values.size());
            v = values[std::min(static_cast<int>(c * n), n - 1)];
        } else if(type == "linear") {
            v = slope * c + intercept;
        } else if(type == "gamma") {
            v = amplitude * std::pow(c, exponent) + offset;
        }
        table[i] = static_cast<uint8_t>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f));
    }
}

// premultiplied ARGB, no row padding
struct FilterImage {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels;

    FilterImage() = default;
    FilterImage(int w, int h) : width(w), height(h), pixels(static_cast<size_t>(w) * h, 0) {}
    bool linear = false;
};

static inline void unpremultiply(uint32_t pixel, int& r, int& g, int& b, int& a)
{
    a = pixel >> 24, r = (pixel >> 16) & 0xff, g = (pixel >> 8) & 0xff, b = pixel & 0xff;
    if(a > 0 && a < 255) {
        r = std::min(255, r * 255 / a);
        g = std::min(255, g * 255 / a);
        b = std::min(255, b * 255 / a);
    }
}

static inline uint32_t premultiply(int r, int g, int b, int a)
{
    r = r * a / 255;
    g = g * a / 255;
    b = b * a / 255;
    return static_cast<uint32_t>(a) << 24 | r << 16 | g << 8 | b;
}

template<typename Function>
static void forEachPixel(FilterImage& image, Function function);

static void toColorSpace(FilterImage& image, bool linear)
{
    if(image.linear == linear)
        return;
    static const auto tables = [] {
        std::array<std::array<uint8_t, 256>, 2> t{};
        for(int i = 0; i < 256; ++i) {
            float c = i / 255.f;
            float toLinear = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
            float toSRGB = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.f / 2.4f) - 0.055f;
            t[0][i] = static_cast<uint8_t>(std::lround(toLinear * 255.f));
            t[1][i] = static_cast<uint8_t>(std::lround(toSRGB * 255.f));
        }
        return t;
    }();
    const auto& table = tables[linear ? 0 : 1];
    forEachPixel(image, [&](int& r, int& g, int& b, int&) {
        r = table[r];
        g = table[g];
        b = table[b];
    });
    image.linear = linear;
}

template<typename Function>
static void forEachPixel(FilterImage& image, Function function)
{
    for(auto& pixel : image.pixels) {
        int r, g, b, a;
        unpremultiply(pixel, r, g, b, a);
        function(r, g, b, a);
        pixel = premultiply(r, g, b, a);
    }
}

static void componentTransfer(const SVGElement* step, FilterImage& image)
{
    uint8_t tables[4][256];
    for(int c = 0; c < 4; ++c) {
        for(int i = 0; i < 256; ++i) {
            tables[c][i] = static_cast<uint8_t>(i);
        }
    }
    for(const auto& node : step->children()) {
        auto func = toSVGElement(node);
        if(!func)
            continue;
        switch(func->id()) {
        case ElementID::FeFuncR: transferTable(func, tables[0]); break;
        case ElementID::FeFuncG: transferTable(func, tables[1]); break;
        case ElementID::FeFuncB: transferTable(func, tables[2]); break;
        case ElementID::FeFuncA: transferTable(func, tables[3]); break;
        default: break;
        }
    }
    forEachPixel(image, [&](int& r, int& g, int& b, int& a) {
        r = tables[0][r];
        g = tables[1][g];
        b = tables[2][b];
        a = tables[3][a];
    });
}

static void colorMatrix(const SVGElement* step, FilterImage& image)
{
    const auto& type = step->getAttribute(PropertyID::Type);
    std::vector<float> m = parseNumbers(step->getAttribute(PropertyID::Values));
    if(type == "luminanceToAlpha") {
        m = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.2125f, 0.7154f, 0.0721f, 0, 0};
    } else if(type == "saturate") {
        float s = m.empty() ? 1.f : m.front();
        m = {0.213f + 0.787f * s, 0.715f - 0.715f * s, 0.072f - 0.072f * s, 0, 0,
             0.213f - 0.213f * s, 0.715f + 0.285f * s, 0.072f - 0.072f * s, 0, 0,
             0.213f - 0.213f * s, 0.715f - 0.715f * s, 0.072f + 0.928f * s, 0, 0,
             0, 0, 0, 1, 0};
    } else if(type == "hueRotate") {
        float angle = (m.empty() ? 0.f : m.front()) * 3.14159265f / 180.f;
        float c = std::cos(angle), s = std::sin(angle);
        m = {0.213f + c * 0.787f - s * 0.213f, 0.715f - c * 0.715f - s * 0.715f, 0.072f - c * 0.072f + s * 0.928f, 0, 0,
             0.213f - c * 0.213f + s * 0.143f, 0.715f + c * 0.285f + s * 0.140f, 0.072f - c * 0.072f - s * 0.283f, 0, 0,
             0.213f - c * 0.213f - s * 0.787f, 0.715f - c * 0.715f + s * 0.715f, 0.072f + c * 0.928f + s * 0.072f, 0, 0,
             0, 0, 0, 1, 0};
    }
    if(m.size() != 20)
        return;
    forEachPixel(image, [&](int& r, int& g, int& b, int& a) {
        float in[4] = {r / 255.f, g / 255.f, b / 255.f, a / 255.f};
        int out[4];
        for(int c = 0; c < 4; ++c) {
            const float* row = m.data() + c * 5;
            float v = row[0] * in[0] + row[1] * in[1] + row[2] * in[2] + row[3] * in[3] + row[4];
            out[c] = static_cast<int>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f));
        }
        r = out[0];
        g = out[1];
        b = out[2];
        a = out[3];
    });
}

static inline void addPixel(int* sum, uint32_t pixel, int sign)
{
    sum[0] += sign * static_cast<int>(pixel >> 24);
    sum[1] += sign * static_cast<int>((pixel >> 16) & 0xff);
    sum[2] += sign * static_cast<int>((pixel >> 8) & 0xff);
    sum[3] += sign * static_cast<int>(pixel & 0xff);
}

static inline uint32_t averagePixel(const int* sum, int count)
{
    uint32_t c[4];
    for(int k = 0; k < 4; ++k)
        c[k] = static_cast<uint32_t>(std::clamp((sum[k] + count / 2) / count, 0, 255));
    return c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3];
}

// box blur of d pixels along one line; pixel i averages [i - lead, i - lead + d - 1]
static void boxLine(const uint32_t* in, uint32_t* out, size_t outStep, int n, int d, int lead)
{
    int sum[4] = {};
    for(int k = -lead; k < d - lead; ++k) {
        if(k >= 0 && k < n)
            addPixel(sum, in[k], 1);
    }
    for(int i = 0; i < n; ++i) {
        out[i * outStep] = averagePixel(sum, d);
        int leaving = i - lead, entering = i - lead + d;
        if(leaving >= 0 && leaving < n)
            addPixel(sum, in[leaving], -1);
        if(entering >= 0 && entering < n)
            addPixel(sum, in[entering], 1);
    }
}

static void gaussianLine(const uint32_t* in, uint32_t* out, size_t outStep, int n, const std::vector<float>& kernel)
{
    int radius = static_cast<int>(kernel.size() / 2);
    for(int i = 0; i < n; ++i) {
        float sum[4] = {};
        for(int k = -radius; k <= radius; ++k) {
            int at = i + k;
            if(at < 0 || at >= n)
                continue;
            uint32_t pixel = in[at];
            float w = kernel[k + radius];
            sum[0] += w * (pixel >> 24);
            sum[1] += w * ((pixel >> 16) & 0xff);
            sum[2] += w * ((pixel >> 8) & 0xff);
            sum[3] += w * (pixel & 0xff);
        }
        uint32_t c[4];
        for(int k = 0; k < 4; ++k)
            c[k] = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(sum[k])), 0, 255));
        c[1] = std::min(c[1], c[0]);
        c[2] = std::min(c[2], c[0]);
        c[3] = std::min(c[3], c[0]);
        out[i * outStep] = c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3];
    }
}

// three box blurs from a deviation of 2 px, a real kernel below
static void blurLines(uint32_t* data, int count, int length, size_t lineStep, size_t pixelStep, float deviation)
{
    if(deviation <= 0.f || length <= 0)
        return;
    std::vector<uint32_t> line(length);
    std::vector<float> kernel;
    int d = 0;
    if(deviation < 2.f) {
        int radius = static_cast<int>(std::ceil(deviation * 3.f));
        float total = 0.f;
        for(int k = -radius; k <= radius; ++k) {
            float w = std::exp(-(k * k) / (2.f * deviation * deviation));
            kernel.push_back(w);
            total += w;
        }
        for(auto& w : kernel)
            w /= total;
    } else {
        d = static_cast<int>(std::floor(deviation * 3.f * std::sqrt(2.f * 3.14159265f) / 4.f + 0.5f));
    }
    for(int j = 0; j < count; ++j) {
        uint32_t* first = data + j * lineStep;
        auto load = [&] {
            for(int i = 0; i < length; ++i)
                line[i] = first[i * pixelStep];
        };
        load();
        if(!kernel.empty()) {
            gaussianLine(line.data(), first, pixelStep, length, kernel);
        } else if(d % 2) {
            for(int pass = 0; pass < 3; ++pass) {
                if(pass)
                    load();
                boxLine(line.data(), first, pixelStep, length, d, d / 2);
            }
        } else {
            boxLine(line.data(), first, pixelStep, length, d, d / 2);
            load();
            boxLine(line.data(), first, pixelStep, length, d, d / 2 - 1);
            load();
            boxLine(line.data(), first, pixelStep, length, d + 1, d / 2);
        }
    }
}

static void gaussianBlur(FilterImage& image, float deviationX, float deviationY)
{
    blurLines(image.pixels.data(), image.height, image.width, image.width, 1, deviationX);
    blurLines(image.pixels.data(), image.width, image.height, 1, image.width, deviationY);
}

// max (dilate) or min (erode) of each channel over 2r + 1 pixels
static void morphology(FilterImage& image, int rx, int ry, bool dilate)
{
    auto pass = [&](int count, int length, size_t lineStep, size_t pixelStep, int r) {
        if(r <= 0)
            return;
        std::vector<uint32_t> line(length);
        for(int j = 0; j < count; ++j) {
            uint32_t* first = image.pixels.data() + j * lineStep;
            for(int i = 0; i < length; ++i)
                line[i] = first[i * pixelStep];
            for(int i = 0; i < length; ++i) {
                uint32_t c[4];
                for(int n = 0; n < 4; ++n)
                    c[n] = dilate ? 0 : 255;
                for(int k = std::max(0, i - r); k <= std::min(length - 1, i + r); ++k) {
                    for(int n = 0; n < 4; ++n) {
                        uint32_t v = (line[k] >> (24 - n * 8)) & 0xff;
                        c[n] = dilate ? std::max(c[n], v) : std::min(c[n], v);
                    }
                }
                if(!dilate && (i - r < 0 || i + r >= length))
                    c[0] = c[1] = c[2] = c[3] = 0;
                first[i * pixelStep] = c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3];
            }
        }
    };
    pass(image.height, image.width, image.width, 1, rx);
    pass(image.width, image.height, 1, image.width, ry);
}

static FilterImage offsetImage(const FilterImage& image, int dx, int dy)
{
    FilterImage out(image.width, image.height);
    out.linear = image.linear;
    for(int y = 0; y < image.height; ++y) {
        int sy = y - dy;
        if(sy < 0 || sy >= image.height)
            continue;
        for(int x = 0; x < image.width; ++x) {
            int sx = x - dx;
            if(sx >= 0 && sx < image.width)
                out.pixels[y * image.width + x] = image.pixels[sy * image.width + sx];
        }
    }
    return out;
}

static uint32_t floodPixel(const SVGElement* step, bool linear)
{
    plutovg_color_t color = {0, 0, 0, 1};
    const auto& text = step->getAttribute(PropertyID::Flood_Color);
    if(!text.empty())
        plutovg_color_parse(&color, text.data(), static_cast<int>(text.length()));
    float opacity = std::clamp(numberAttribute(step, PropertyID::Flood_Opacity, 1.f), 0.f, 1.f);
    const auto& opacityText = step->getAttribute(PropertyID::Flood_Opacity);
    if(!opacityText.empty() && opacityText.back() == '%')
        opacity = std::clamp(opacity / 100.f, 0.f, 1.f);
    auto channel = [linear](float v) {
        v = std::clamp(v, 0.f, 1.f);
        return static_cast<int>(std::lround((linear ? (v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f)) : v) * 255.f));
    };
    auto alpha = [](float v) { return static_cast<int>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f)); };
    return premultiply(channel(color.r), channel(color.g), channel(color.b), alpha(color.a * opacity));
}

// Porter-Duff on premultiplied pixels
static FilterImage composite(const FilterImage& a, const FilterImage& b, const std::string& op, const float* k)
{
    FilterImage out(a.width, a.height);
    out.linear = a.linear;
    for(size_t i = 0; i < out.pixels.size(); ++i) {
        uint32_t pa = a.pixels[i], pb = b.pixels[i];
        float ca[4] = {(pa >> 24) / 255.f, ((pa >> 16) & 0xff) / 255.f, ((pa >> 8) & 0xff) / 255.f, (pa & 0xff) / 255.f};
        float cb[4] = {(pb >> 24) / 255.f, ((pb >> 16) & 0xff) / 255.f, ((pb >> 8) & 0xff) / 255.f, (pb & 0xff) / 255.f};
        float fa = 1.f, fb = 1.f - ca[0];
        if(op == "in") {
            fa = cb[0], fb = 0.f;
        } else if(op == "out") {
            fa = 1.f - cb[0], fb = 0.f;
        } else if(op == "atop") {
            fa = cb[0], fb = 1.f - ca[0];
        } else if(op == "xor") {
            fa = 1.f - cb[0], fb = 1.f - ca[0];
        } else if(op == "lighter") {
            fa = 1.f, fb = 1.f;
        }
        float c[4];
        for(int n = 0; n < 4; ++n) {
            if(op == "arithmetic")
                c[n] = k[0] * ca[n] * cb[n] + k[1] * ca[n] + k[2] * cb[n] + k[3];
            else
                c[n] = ca[n] * fa + cb[n] * fb;
            c[n] = std::clamp(c[n], 0.f, 1.f);
        }
        uint32_t v[4];
        for(int n = 0; n < 4; ++n)
            v[n] = static_cast<uint32_t>(std::lround(std::min(c[n], n ? c[0] : 1.f) * 255.f));
        out.pixels[i] = v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3];
    }
    return out;
}

// blend in over in2
static FilterImage blend(const FilterImage& a, const FilterImage& b, const std::string& mode)
{
    if(mode.empty() || mode == "normal")
        return composite(a, b, "over", nullptr);
    FilterImage out(a.width, a.height);
    out.linear = a.linear;
    for(size_t i = 0; i < out.pixels.size(); ++i) {
        uint32_t pa = a.pixels[i], pb = b.pixels[i];
        float aa = (pa >> 24) / 255.f, ab = (pb >> 24) / 255.f;
        float ra = aa + ab - aa * ab;
        uint32_t v[4] = {static_cast<uint32_t>(std::lround(ra * 255.f)), 0, 0, 0};
        for(int n = 1; n < 4; ++n) {
            int shift = 24 - n * 8;
            float sa = ((pa >> shift) & 0xff) / 255.f, sb = ((pb >> shift) & 0xff) / 255.f;
            float ua = aa > 0.f ? sa / aa : 0.f, ub = ab > 0.f ? sb / ab : 0.f;
            float mixed = ua;
            if(mode == "multiply")
                mixed = ua * ub;
            else if(mode == "screen")
                mixed = ua + ub - ua * ub;
            else if(mode == "darken")
                mixed = std::min(ua, ub);
            else if(mode == "lighten")
                mixed = std::max(ua, ub);
            float c = (1.f - ab) * sa + (1.f - aa) * sb + aa * ab * mixed;
            v[n] = static_cast<uint32_t>(std::lround(std::clamp(c, 0.f, ra) * 255.f));
        }
        out.pixels[i] = v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3];
    }
    return out;
}

Point SVGFilterElement::reach() const
{
    Point reach(0.f, 0.f);
    for(const auto& child : children()) {
        auto step = toSVGElement(child);
        if(!step)
            continue;
        auto numbers = [&](PropertyID id) {
            auto values = parseNumbers(step->getAttribute(id));
            float x = values.empty() ? 0.f : std::abs(values[0]);
            return Point(x, values.size() > 1 ? std::abs(values[1]) : x);
        };
        Point blur = numbers(PropertyID::StdDeviation);
        float dx = std::abs(numberAttribute(step, PropertyID::Dx, 0.f)), dy = std::abs(numberAttribute(step, PropertyID::Dy, 0.f));
        switch(step->id()) {
        case ElementID::FeGaussianBlur:
            reach.x += 3.f * blur.x, reach.y += 3.f * blur.y;
            break;
        case ElementID::FeDropShadow:
            if(!step->hasAttribute(PropertyID::Dx))
                dx = 2.f;
            if(!step->hasAttribute(PropertyID::Dy))
                dy = 2.f;
            reach.x += 3.f * blur.x + dx, reach.y += 3.f * blur.y + dy;
            break;
        case ElementID::FeOffset:
            reach.x += dx, reach.y += dy;
            break;
        case ElementID::FeMorphology: {
            Point radius = numbers(PropertyID::Radius);
            reach.x += radius.x, reach.y += radius.y;
            break;
        }
        default:
            break;
        }
    }
    return reach;
}

bool SVGFilterElement::usesRegion() const
{
    for(const auto& child : children()) {
        auto step = toSVGElement(child);
        if(step && step->id() != ElementID::FeColorMatrix && step->id() != ElementID::FeComponentTransfer)
            return true;
    }
    return false;
}

void SVGFilterElement::applyFilter(Canvas& canvas, const Transform& transform) const
{
    // a recording canvas has no pixels
    if(canvas.recording()) {
        canvas.markUnsupported();
        return;
    }
    auto surface = canvas.surface();
    int width = plutovg_surface_get_width(surface);
    int height = plutovg_surface_get_height(surface);
    int stride = plutovg_surface_get_stride(surface);
    auto data = plutovg_surface_get_data(surface);
    if(width <= 0 || height <= 0)
        return;

    FilterImage source(width, height);
    for(int y = 0; y < height; ++y)
        std::memcpy(&source.pixels[y * width], data + stride * y, width * 4);

    const float scaleX = transform.xScale(), scaleY = transform.yScale();
    std::map<std::string, FilterImage> results;
    FilterImage previous = source;
    auto inputImage = [&](const std::string& name) -> FilterImage {
        if(name == "SourceGraphic")
            return source;
        if(name == "SourceAlpha") {
            FilterImage alpha = source;
            for(auto& pixel : alpha.pixels)
                pixel &= 0xff000000;
            return alpha;
        }
        auto it = results.find(name);
        return it == results.end() ? previous : it->second;
    };
    auto deviationOf = [&](const SVGElement* step, float& x, float& y) {
        auto deviation = parseNumbers(step->getAttribute(PropertyID::StdDeviation));
        x = deviation.empty() ? 0.f : deviation[0];
        y = deviation.size() > 1 ? deviation[1] : x;
        return x >= 0.f && y >= 0.f;
    };

    auto linearFor = [this](const SVGElement* step) {
        for(const SVGElement* e = step; e; e = e == step ? this : e->parentElement()) {
            const auto& value = e->getAttribute(PropertyID::Color_Interpolation_Filters);
            if(!value.empty() && value != "inherit")
                return value == "linearRGB";
        }
        return true;
    };

    for(const auto& child : children()) {
        auto step = toSVGElement(child);
        if(!step)
            continue;
        const bool linear = linearFor(step);
        auto input = [&](const std::string& name) {
            FilterImage image = inputImage(name);
            toColorSpace(image, linear);
            return image;
        };
        FilterImage out;
        switch(step->id()) {
        case ElementID::FeComponentTransfer:
            out = input(step->getAttribute(PropertyID::In));
            componentTransfer(step, out);
            break;
        case ElementID::FeColorMatrix:
            out = input(step->getAttribute(PropertyID::In));
            colorMatrix(step, out);
            break;
        case ElementID::FeGaussianBlur: {
            out = input(step->getAttribute(PropertyID::In));
            float x, y;
            if(deviationOf(step, x, y))
                gaussianBlur(out, x * scaleX, y * scaleY);
            else
                out = FilterImage(width, height);
            break;
        }
        case ElementID::FeOffset: {
            float dx = numberAttribute(step, PropertyID::Dx, 0.f), dy = numberAttribute(step, PropertyID::Dy, 0.f);
            // no color conversion needed
            out = offsetImage(inputImage(step->getAttribute(PropertyID::In)), static_cast<int>(std::lround(dx * scaleX)), static_cast<int>(std::lround(dy * scaleY)));
            break;
        }
        case ElementID::FeMorphology: {
            // no color conversion needed
            out = inputImage(step->getAttribute(PropertyID::In));
            auto radius = parseNumbers(step->getAttribute(PropertyID::Radius));
            float rx = radius.empty() ? 0.f : radius[0], ry = radius.size() > 1 ? radius[1] : rx;
            if(rx < 0.f || ry < 0.f)
                out = FilterImage(width, height);
            else if(rx > 0.f && ry > 0.f)
                morphology(out, static_cast<int>(rx * scaleX), static_cast<int>(ry * scaleY), step->getAttribute(PropertyID::Operator) == "dilate");
            break;
        }
        case ElementID::FeFlood:
            out = FilterImage(width, height);
            out.linear = linear;
            std::fill(out.pixels.begin(), out.pixels.end(), floodPixel(step, linear));
            break;
        case ElementID::FeBlend:
            out = blend(input(step->getAttribute(PropertyID::In)), input(step->getAttribute(PropertyID::In2)), step->getAttribute(PropertyID::Mode));
            break;
        case ElementID::FeComposite: {
            float k[4] = {numberAttribute(step, PropertyID::K1, 0.f), numberAttribute(step, PropertyID::K2, 0.f),
                          numberAttribute(step, PropertyID::K3, 0.f), numberAttribute(step, PropertyID::K4, 0.f)};
            const auto& op = step->getAttribute(PropertyID::Operator);
            out = composite(input(step->getAttribute(PropertyID::In)), input(step->getAttribute(PropertyID::In2)), op.empty() ? "over" : op, k);
            break;
        }
        case ElementID::FeMerge: {
            out = FilterImage(width, height);
            out.linear = linear;
            for(const auto& node : step->children()) {
                auto mergeNode = toSVGElement(node);
                if(mergeNode && mergeNode->id() == ElementID::FeMergeNode)
                    out = composite(input(mergeNode->getAttribute(PropertyID::In)), out, "over", nullptr);
            }
            break;
        }
        case ElementID::FeDropShadow: {
            FilterImage in = input(step->getAttribute(PropertyID::In));
            FilterImage shadow = in;
            float x, y;
            if(!deviationOf(step, x, y))
                x = y = 0.f;
            gaussianBlur(shadow, x * scaleX, y * scaleY);
            float dx = numberAttribute(step, PropertyID::Dx, 2.f), dy = numberAttribute(step, PropertyID::Dy, 2.f);
            shadow = offsetImage(shadow, static_cast<int>(std::lround(dx * scaleX)), static_cast<int>(std::lround(dy * scaleY)));
            FilterImage flood(width, height);
            flood.linear = linear;
            std::fill(flood.pixels.begin(), flood.pixels.end(), floodPixel(step, linear));
            shadow = composite(flood, shadow, "in", nullptr);
            out = composite(in, shadow, "over", nullptr);
            break;
        }
        default:
            // unsupported primitives pass their input through
            out = input(step->getAttribute(PropertyID::In));
            break;
        }
        const auto& result = step->getAttribute(PropertyID::Result);
        if(!result.empty())
            results[result] = out;
        previous = std::move(out);
    }

    toColorSpace(previous, false);
    for(int y = 0; y < height; ++y)
        std::memcpy(data + stride * y, &previous.pixels[y * width], width * 4);
}

void SVGMaskElement::layoutElement(const SVGLayoutState& state)
{
    m_mask_type = state.mask_type();
    SVGElement::layoutElement(state);
}

} // namespace yurba::svg
