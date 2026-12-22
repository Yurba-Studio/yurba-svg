#include <yurba/svg/svg.h>
#include "element.h"
#include "parser_utils.h"

#include <cassert>

namespace yurba::svg
{

	struct SimpleSelector;

	using Selector = std::vector<SimpleSelector>;
	using SelectorList = std::vector<Selector>;

	struct AttributeSelector
	{
			enum class MatchType
			{
				None,
				Equals,
				Contains,
				Includes,
				StartsWith,
				EndsWith,
				DashEquals
			};

			MatchType matchType{MatchType::None};
			PropertyID id{PropertyID::Unknown};
			std::string value;
	};

	struct PseudoClassSelector
	{
			enum class Type
			{
				Unknown,
				Empty,
				Root,
				Is,
				Not,
				FirstChild,
				LastChild,
				OnlyChild,
				FirstOfType,
				LastOfType,
				OnlyOfType
			};

			Type type{Type::Unknown};
			SelectorList subSelectors;
	};

	struct SimpleSelector
	{
			enum class Combinator
			{
				None,
				Descendant,
				Child,
				DirectAdjacent,
				InDirectAdjacent
			};

			explicit SimpleSelector(Combinator combinator) : combinator(combinator) {}

			Combinator combinator{Combinator::Descendant};
			ElementID id{ElementID::Star};
			std::vector<AttributeSelector> attributeSelectors;
			std::vector<PseudoClassSelector> pseudoClassSelectors;
	};

	struct Declaration
	{
			PropertyID id{PropertyID::Unknown};
			bool important{false};
			std::string value;
	};

	using DeclarationList = std::vector<Declaration>;

	struct Rule
	{
			SelectorList selectors;
			DeclarationList declarations;
	};

	class RuleData
	{
		public:
			RuleData(const Selector& selector, const DeclarationList& declarations, size_t specificity, size_t position)
				: m_selector(selector), m_declarations(declarations), m_specificity(specificity), m_position(position)
			{
			}

			bool isLessThan(const RuleData& rule) const
			{
				return std::tie(m_specificity, m_position) < std::tie(rule.m_specificity, rule.m_position);
			}

			const Selector& selector() const { return m_selector; }

			const DeclarationList& declarations() const { return m_declarations; }

			size_t specificity() const { return m_specificity; }

			size_t position() const { return m_position; }

			bool match(const SVGElement* element) const;

		private:
			Selector m_selector;
			DeclarationList m_declarations;
			size_t m_specificity;
			size_t m_position;
	};

	inline bool operator<(const RuleData& a, const RuleData& b)
	{
		return a.isLessThan(b);
	}

	using RuleDataList = std::vector<RuleData>;

	constexpr bool equals(std::string_view value, std::string_view subvalue)
	{
		return value.compare(subvalue) == 0;
	}

	constexpr bool contains(std::string_view value, std::string_view subvalue)
	{
		return value.find(subvalue) != std::string_view::npos;
	}

	constexpr bool includes(std::string_view value, std::string_view subvalue)
	{
		if(subvalue.empty() || subvalue.length() > value.length()) return false;

		std::string_view input(value);
		while(!input.empty())
		{
			skipOptionalSpaces(input);

			std::string_view start(input);
			while(!input.empty() && !IS_WS(input.front()))
				input.remove_prefix(1);

			if(subvalue == start.substr(0, start.length() - input.length()))
			{
				return true;
			}
		}

		return false;
	}

	constexpr bool startswith(std::string_view value, std::string_view subvalue)
	{
		if(subvalue.empty() || subvalue.length() > value.length()) return false;
		return subvalue == value.substr(0, subvalue.size());
	}

	constexpr bool endswith(std::string_view value, std::string_view subvalue)
	{
		if(subvalue.empty() || subvalue.length() > value.length()) return false;
		return subvalue == value.substr(value.size() - subvalue.size(), subvalue.size());
	}

	constexpr bool dashequals(std::string_view value, std::string_view subvalue)
	{
		if(startswith(value, subvalue)) return (value.length() == subvalue.length() || value.at(subvalue.length()) == '-');
		return false;
	}

	static bool matchAttributeSelector(const AttributeSelector& selector, const SVGElement* element)
	{
		const auto& value = element->getAttribute(selector.id);

		if(selector.matchType == AttributeSelector::MatchType::None) return !value.empty();
		if(selector.matchType == AttributeSelector::MatchType::Equals) return equals(value, selector.value);
		if(selector.matchType == AttributeSelector::MatchType::Contains) return contains(value, selector.value);
		if(selector.matchType == AttributeSelector::MatchType::Includes) return includes(value, selector.value);
		if(selector.matchType == AttributeSelector::MatchType::StartsWith) return startswith(value, selector.value);
		if(selector.matchType == AttributeSelector::MatchType::EndsWith) return endswith(value, selector.value);
		if(selector.matchType == AttributeSelector::MatchType::DashEquals) return dashequals(value, selector.value);
		return false;
	}

	static bool matchSelector(const Selector& selector, const SVGElement* element);

	static bool isFirstOfType(const SVGElement* element)
	{
		for(auto sibling = element->previousElement(); sibling; sibling = sibling->previousElement())
		{
			if(sibling->id() == element->id()) return false;
		}

		return true;
	}

	static bool isLastOfType(const SVGElement* element)
	{
		for(auto sibling = element->nextElement(); sibling; sibling = sibling->nextElement())
		{
			if(sibling->id() == element->id()) return false;
		}

		return true;
	}

	static bool matchPseudoClassSelector(const PseudoClassSelector& selector, const SVGElement* element)
	{
		if(selector.type == PseudoClassSelector::Type::Empty) return element->children().empty();
		if(selector.type == PseudoClassSelector::Type::Root) return element->isRootElement();

		if(selector.type == PseudoClassSelector::Type::Is)
		{
			for(const auto& subSelector : selector.subSelectors)
			{
				if(matchSelector(subSelector, element)) return true;
			}

			return false;
		}

		if(selector.type == PseudoClassSelector::Type::Not)
		{
			for(const auto& subSelector : selector.subSelectors)
			{
				if(matchSelector(subSelector, element)) return false;
			}

			return true;
		}

		if(selector.type == PseudoClassSelector::Type::FirstChild) return !element->previousElement();
		if(selector.type == PseudoClassSelector::Type::LastChild) return !element->nextElement();
		if(selector.type == PseudoClassSelector::Type::OnlyChild) return !(element->previousElement() || element->nextElement());

		if(selector.type == PseudoClassSelector::Type::FirstOfType) return isFirstOfType(element);
		if(selector.type == PseudoClassSelector::Type::LastOfType) return isLastOfType(element);
		if(selector.type == PseudoClassSelector::Type::OnlyOfType) return isFirstOfType(element) && isLastOfType(element);

		return false;
	}

	static bool matchSimpleSelector(const SimpleSelector& selector, const SVGElement* element)
	{
		if(selector.id != ElementID::Star && selector.id != element->id()) return false;

		for(const auto& sel : selector.attributeSelectors)
		{
			if(!matchAttributeSelector(sel, element))
			{
				return false;
			}
		}

		for(const auto& sel : selector.pseudoClassSelectors)
		{
			if(!matchPseudoClassSelector(sel, element))
			{
				return false;
			}
		}

		return true;
	}

	// how far a failed match reaches: the search for an earlier part stops where another candidate can't help either
	enum class Match
	{
		Yes,
		No,
		NoSibling, // no earlier sibling can match
		NoAncestor // nor any ancestor
	};

	static Match matchUpTo(Selector::const_reverse_iterator it, Selector::const_reverse_iterator end, const SVGElement* element)
	{
		if(!matchSimpleSelector(*it, element)) return Match::No;

		const auto combinator = it->combinator;
		if(++it == end) return Match::Yes;

		switch(combinator)
		{
		case SimpleSelector::Combinator::Child:
			element = element->parentElement();
			return element ? matchUpTo(it, end, element) : Match::NoAncestor;

		case SimpleSelector::Combinator::Descendant:
			while((element = element->parentElement()))
			{
				const Match match = matchUpTo(it, end, element);
				if(match == Match::Yes || match == Match::NoAncestor) return match;
			}

			return Match::NoAncestor;

		case SimpleSelector::Combinator::DirectAdjacent:
			element = element->previousElement();
			return element ? matchUpTo(it, end, element) : Match::NoSibling;

		case SimpleSelector::Combinator::InDirectAdjacent:
			while((element = element->previousElement()))
			{
				const Match match = matchUpTo(it, end, element);
				if(match != Match::No) return match;
			}

			return Match::NoSibling;

		case SimpleSelector::Combinator::None:
			assert(false);
		}

		return Match::No;
	}

	static bool matchSelector(const Selector& selector, const SVGElement* element)
	{
		return !selector.empty() && matchUpTo(selector.rbegin(), selector.rend(), element) == Match::Yes;
	}

	bool RuleData::match(const SVGElement* element) const
	{
		return matchSelector(m_selector, element);
	}

	constexpr bool IS_CSS_STARTNAMECHAR(int c)
	{
		// the bytes of a UTF-8 character too
		return IS_ALPHA(c) || c == '_' || c == '-' || (c & 0x80) != 0;
	}

	constexpr bool IS_CSS_NAMECHAR(int c)
	{
		return IS_CSS_STARTNAMECHAR(c) || IS_NUM(c);
	}

	static void appendUtf8(std::string& output, unsigned int cp)
	{
		char c[5] = {0, 0, 0, 0, 0};
		if(cp < 0x80)
		{
			c[1] = 0;
			c[0] = char(cp);
		}
		else if(cp < 0x800)
		{
			c[2] = 0;
			c[1] = char((cp & 0x3F) | 0x80);
			cp >>= 6;
			c[0] = char(cp | 0xC0);
		}
		else if(cp < 0x10000)
		{
			c[3] = 0;
			c[2] = char((cp & 0x3F) | 0x80);
			cp >>= 6;
			c[1] = char((cp & 0x3F) | 0x80);
			cp >>= 6;
			c[0] = char(cp | 0xE0);
		}
		else if(cp < 0x200000)
		{
			c[4] = 0;
			c[3] = char((cp & 0x3F) | 0x80);
			cp >>= 6;
			c[2] = char((cp & 0x3F) | 0x80);
			cp >>= 6;
			c[1] = char((cp & 0x3F) | 0x80);
			cp >>= 6;
			c[0] = char(cp | 0xF0);
		}

		output.append(c);
	}

	// what follows a backslash: up to six hex digits and a space, or the character itself
	static void readCSSEscape(std::string_view& input, std::string& output)
	{
		unsigned int cp = 0;
		int digits = 0;
		while(digits < 6 && !input.empty() && isIntegralDigit(input.front(), 16))
		{
			cp = cp * 16 + static_cast<unsigned int>(toIntegralDigit(input.front()));
			input.remove_prefix(1);
			++digits;
		}

		if(digits > 0)
		{
			appendUtf8(output, cp);
			if(!input.empty() && IS_WS(input.front())) input.remove_prefix(1);
		}
		else if(!input.empty())
		{
			output.push_back(input.front());
			input.remove_prefix(1);
		}
	}

	static bool readCSSIdentifier(std::string_view& input, std::string& output)
	{
		output.clear();
		while(!input.empty())
		{
			const char c = input.front();
			const bool escape = c == '\\' && input.size() > 1;
			if(!escape && !(output.empty() ? IS_CSS_STARTNAMECHAR(c) : IS_CSS_NAMECHAR(c))) break;

			input.remove_prefix(1);
			if(escape)
				readCSSEscape(input, output);
			else
				output.push_back(c);
		}

		return !output.empty();
	}

	static bool parseTagSelector(std::string_view& input, SimpleSelector& simpleSelector)
	{
		std::string name;
		if(skipDelimiter(input, '*'))
			simpleSelector.id = ElementID::Star;
		else if(readCSSIdentifier(input, name))
			simpleSelector.id = elementid(name);
		else
			return false;

		return true;
	}

	static bool parseIdSelector(std::string_view& input, SimpleSelector& simpleSelector)
	{
		AttributeSelector a;
		a.id = PropertyID::Id;
		a.matchType = AttributeSelector::MatchType::Equals;

		if(!readCSSIdentifier(input, a.value)) return false;

		simpleSelector.attributeSelectors.push_back(std::move(a));
		return true;
	}

	static bool parseClassSelector(std::string_view& input, SimpleSelector& simpleSelector)
	{
		AttributeSelector a;
		a.id = PropertyID::Class;
		a.matchType = AttributeSelector::MatchType::Includes;

		if(!readCSSIdentifier(input, a.value)) return false;

		simpleSelector.attributeSelectors.push_back(std::move(a));
		return true;
	}

	static bool parseAttributeSelector(std::string_view& input, SimpleSelector& simpleSelector)
	{
		std::string name;
		skipOptionalSpaces(input);
		if(!readCSSIdentifier(input, name)) return false;

		AttributeSelector a;
		a.id = propertyid(name);
		a.matchType = AttributeSelector::MatchType::None;

		if(skipDelimiter(input, '='))
			a.matchType = AttributeSelector::MatchType::Equals;
		else if(skipString(input, "*="))
			a.matchType = AttributeSelector::MatchType::Contains;
		else if(skipString(input, "~="))
			a.matchType = AttributeSelector::MatchType::Includes;
		else if(skipString(input, "^="))
			a.matchType = AttributeSelector::MatchType::StartsWith;
		else if(skipString(input, "$="))
			a.matchType = AttributeSelector::MatchType::EndsWith;
		else if(skipString(input, "|="))
			a.matchType = AttributeSelector::MatchType::DashEquals;

		if(a.matchType != AttributeSelector::MatchType::None)
		{
			skipOptionalSpaces(input);
			if(!readCSSIdentifier(input, a.value))
			{
				if(input.empty() || !(input.front() == '\"' || input.front() == '\'')) return false;

				auto quote = input.front();
				input.remove_prefix(1);

				auto n = input.find(quote);
				if(n == std::string_view::npos) return false;

				a.value.assign(input.substr(0, n));
				input.remove_prefix(n + 1);
			}
		}

		skipOptionalSpaces(input);
		if(!skipDelimiter(input, ']')) return false;

		simpleSelector.attributeSelectors.push_back(std::move(a));
		return true;
	}

	// of :not() and :is() in each other
	constexpr int kMaxSelectorDepth = 32;

	static bool parseSelectors(std::string_view& input, SelectorList& selectors, int depth);

	static bool parsePseudoClassSelector(std::string_view& input, SimpleSelector& simpleSelector, int depth)
	{
		const bool isPseudoElement = skipDelimiter(input, ':');
		std::string name;
		if(!readCSSIdentifier(input, name)) return false;

		// no element matches ::before and the like
		PseudoClassSelector selector;
		if(isPseudoElement)
			selector.type = PseudoClassSelector::Type::Unknown;
		else if(name.compare("empty") == 0)
			selector.type = PseudoClassSelector::Type::Empty;
		else if(name.compare("root") == 0)
			selector.type = PseudoClassSelector::Type::Root;
		else if(name.compare("is") == 0)
			selector.type = PseudoClassSelector::Type::Is;
		else if(name.compare("not") == 0)
			selector.type = PseudoClassSelector::Type::Not;
		else if(name.compare("first-child") == 0)
			selector.type = PseudoClassSelector::Type::FirstChild;
		else if(name.compare("last-child") == 0)
			selector.type = PseudoClassSelector::Type::LastChild;
		else if(name.compare("only-child") == 0)
			selector.type = PseudoClassSelector::Type::OnlyChild;
		else if(name.compare("first-of-type") == 0)
			selector.type = PseudoClassSelector::Type::FirstOfType;
		else if(name.compare("last-of-type") == 0)
			selector.type = PseudoClassSelector::Type::LastOfType;
		else if(name.compare("only-of-type") == 0)
			selector.type = PseudoClassSelector::Type::OnlyOfType;

		if(selector.type == PseudoClassSelector::Type::Is || selector.type == PseudoClassSelector::Type::Not)
		{
			skipOptionalSpaces(input);
			if(!skipDelimiter(input, '(')) return false;

			skipOptionalSpaces(input);
			if(depth >= kMaxSelectorDepth || !parseSelectors(input, selector.subSelectors, depth + 1)) return false;

			skipOptionalSpaces(input);
			if(!skipDelimiter(input, ')'))
			{
				return false;
			}
		}

		simpleSelector.pseudoClassSelectors.push_back(std::move(selector));
		return true;
	}

	static bool parseSimpleSelector(std::string_view& input, SimpleSelector& simpleSelector, bool& failed, int depth)
	{
		auto consumed = parseTagSelector(input, simpleSelector);

		do
		{
			if(skipDelimiter(input, '#'))
				failed = !parseIdSelector(input, simpleSelector);
			else if(skipDelimiter(input, '.'))
				failed = !parseClassSelector(input, simpleSelector);
			else if(skipDelimiter(input, '['))
				failed = !parseAttributeSelector(input, simpleSelector);
			else if(skipDelimiter(input, ':'))
				failed = !parsePseudoClassSelector(input, simpleSelector, depth);
			else
				break;

			consumed = true;
		} while(!failed);

		return consumed && !failed;
	}

	static bool parseCombinator(std::string_view& input, SimpleSelector::Combinator& combinator)
	{
		combinator = SimpleSelector::Combinator::None;
		while(!input.empty() && IS_WS(input.front()))
		{
			combinator = SimpleSelector::Combinator::Descendant;
			input.remove_prefix(1);
		}

		if(skipDelimiterAndOptionalSpaces(input, '>'))
			combinator = SimpleSelector::Combinator::Child;
		else if(skipDelimiterAndOptionalSpaces(input, '+'))
			combinator = SimpleSelector::Combinator::DirectAdjacent;
		else if(skipDelimiterAndOptionalSpaces(input, '~'))
			combinator = SimpleSelector::Combinator::InDirectAdjacent;

		return combinator != SimpleSelector::Combinator::None;
	}

	static bool parseSelector(std::string_view& input, Selector& selector, int depth)
	{
		auto combinator = SimpleSelector::Combinator::None;
		do
		{
			bool failed = false;
			SimpleSelector simpleSelector(combinator);
			if(!parseSimpleSelector(input, simpleSelector, failed, depth))
				return !failed && (combinator == SimpleSelector::Combinator::Descendant);

			selector.push_back(std::move(simpleSelector));
		} while(parseCombinator(input, combinator));

		return true;
	}

	static bool parseSelectors(std::string_view& input, SelectorList& selectors, int depth)
	{
		do
		{
			Selector selector;
			if(!parseSelector(input, selector, depth)) return false;
			selectors.push_back(std::move(selector));
		} while(skipDelimiterAndOptionalSpaces(input, ','));

		return true;
	}

	// one with nothing wrong in it, up to its end
	static bool parseDeclaration(std::string_view& input, Declaration& declaration)
	{
		std::string name;
		if(!readCSSIdentifier(input, name)) return false;

		skipOptionalSpaces(input);
		if(!skipDelimiter(input, ':')) return false;

		skipOptionalSpaces(input);

		std::string_view value(input);
		while(!input.empty() && !(input.front() == '!' || input.front() == ';' || input.front() == '}'))
			input.remove_prefix(1);

		value.remove_suffix(input.length());
		stripTrailingSpaces(value);
		if(value.empty()) return false;

		declaration.id = csspropertyid(name);
		declaration.value.assign(value);

		if(skipDelimiter(input, '!'))
		{
			skipOptionalSpaces(input);
			if(!skipString(input, "important")) return false;

			declaration.important = true;
			skipOptionalSpaces(input);
		}

		return input.empty() || input.front() == ';' || input.front() == '}';
	}

	// up to a closing bracket or the end; wrong ones are left out
	static DeclarationList parseDeclarations(std::string_view& input)
	{
		DeclarationList declarations;
		while(true)
		{
			while(!input.empty() && (input.front() == ';' || IS_WS(input.front())))
				input.remove_prefix(1);

			if(input.empty() || input.front() == '}') return declarations;

			Declaration declaration;
			const bool right = parseDeclaration(input, declaration);
			if(right && declaration.id != PropertyID::Unknown) declarations.push_back(std::move(declaration));

			while(!input.empty() && input.front() != ';' && input.front() != '}')
				input.remove_prefix(1);
		}
	}

	static bool parseRule(std::string_view input, Rule& rule)
	{
		if(!parseSelectors(input, rule.selectors, 0) || !skipDelimiter(input, '{')) return false;

		rule.declarations = parseDeclarations(input);
		return true;
	}

	// The next rule of a sheet, whatever is in it: up to the end of its block, an at-rule also up to a ';'.
	static std::string_view takeRule(std::string_view& input)
	{
		const bool isAtRule = input.starts_with('@');
		int braces = 0;
		int parentheses = 0;
		char quote = 0;
		size_t end = 0;

		while(end < input.size())
		{
			const char c = input[end++];
			if(c == '\\')
			{
				++end;
			}
			else if(quote)
			{
				// a string can't have a line break
				if(c == quote || c == '\n') quote = 0;
			}
			else if(c == '"' || c == '\'')
			{
				quote = c;
			}
			else if(c == '(')
			{
				++parentheses;
			}
			else if(c == ')')
			{
				if(parentheses > 0) --parentheses;
			}
			else if(c == '{')
			{
				++braces;
			}
			else if(c == '}')
			{
				if(braces > 0 && --braces == 0) break;
			}
			else if(c == ';' && isAtRule && braces == 0 && parentheses == 0)
			{
				break;
			}
		}

		const std::string_view rule = input.substr(0, end);
		input.remove_prefix(rule.size());
		return rule;
	}

	static size_t specificityOf(const Selector& selector)
	{
		size_t specificity = 0;
		for(const auto& simpleSelector : selector)
		{
			specificity += (simpleSelector.id == ElementID::Star) ? 0x0 : 0x1;
			for(const auto& attributeSelector : simpleSelector.attributeSelectors)
				specificity += (attributeSelector.id == PropertyID::Id) ? 0x10000 : 0x100;

			for(const auto& pseudoClass : simpleSelector.pseudoClassSelectors)
			{
				// :is() and :not() count as the largest of their selectors
				size_t largest = pseudoClass.subSelectors.empty() ? 0x100 : 0;
				for(const auto& subSelector : pseudoClass.subSelectors)
					largest = std::max(largest, specificityOf(subSelector));

				specificity += largest;
			}
		}

		return specificity;
	}

	static RuleDataList parseStyleSheet(std::string_view input)
	{
		RuleDataList rules;
		while(skipOptionalSpaces(input))
		{
			const std::string_view text = takeRule(input);
			if(text.starts_with('@')) continue;

			// a wrong rule is left out, the ones after it count
			Rule rule;
			if(!parseRule(text, rule)) continue;

			for(const auto& selector : rule.selectors)
				rules.emplace_back(selector, rule.declarations, specificityOf(selector), rules.size());
		}

		return rules;
	}

	static SelectorList parseQuerySelectors(std::string_view input)
	{
		SelectorList selectors;
		stripLeadingAndTrailingSpaces(input);

		if(!parseSelectors(input, selectors, 0) || !input.empty())
		{
			return SelectorList();
		}

		return selectors;
	}

	inline void parseInlineStyle(std::string_view input, SVGElement* element)
	{
		for(const auto& declaration : parseDeclarations(input))
			element->setAttribute(declaration.important ? 0x10000 : 0x100, declaration.id, declaration.value);
	}

	inline void removeStyleComments(std::string& value)
	{
		auto start = value.find("/*");
		while(start != std::string::npos)
		{
			const auto end = value.find("*/", start + 2);
			if(end == std::string::npos)
			{
				value.erase(start);
				return;
			}

			value.erase(start, end + 2 - start);
			start = value.find("/*", start);
		}
	}

	inline bool decodeText(std::string_view input, std::string& output)
	{
		output.clear();
		while(!input.empty())
		{
			auto ch = input.front();
			input.remove_prefix(1);

			if(ch != '&')
			{
				output.push_back(ch);
				continue;
			}

			if(skipDelimiter(input, '#'))
			{
				int base = 10;
				if(skipDelimiter(input, 'x')) base = 16;

				unsigned int cp;
				if(!parseInteger(input, cp, base)) return false;

				appendUtf8(output, cp);
			}
			else
			{
				if(skipString(input, "amp"))
				{
					output.push_back('&');
				}
				else if(skipString(input, "lt"))
				{
					output.push_back('<');
				}
				else if(skipString(input, "gt"))
				{
					output.push_back('>');
				}
				else if(skipString(input, "quot"))
				{
					output.push_back('\"');
				}
				else if(skipString(input, "apos"))
				{
					output.push_back('\'');
				}
				else
				{
					return false;
				}
			}

			if(!skipDelimiter(input, ';'))
			{
				return false;
			}
		}

		return true;
	}

	constexpr bool IS_STARTNAMECHAR(int c)
	{
		return IS_ALPHA(c) || c == '_' || c == ':';
	}

	constexpr bool IS_NAMECHAR(int c)
	{
		return IS_STARTNAMECHAR(c) || IS_NUM(c) || c == '-' || c == '.';
	}

	inline bool readIdentifier(std::string_view& input, std::string& output)
	{
		if(input.empty() || !IS_STARTNAMECHAR(input.front())) return false;

		output.clear();
		do
		{
			output.push_back(input.front());
			input.remove_prefix(1);
		} while(!input.empty() && IS_NAMECHAR(input.front()));

		return true;
	}

	bool Document::parse(const char* data, size_t length)
	{
		std::string buffer;
		std::string styleSheet;
		std::string styleText;
		SVGElement* currentElement = nullptr;
		int depth = 0;
		int ignoring = 0;

		auto handleText = [&](std::string_view text, bool in_cdata)
		{
			if(text.empty() || currentElement == nullptr || ignoring > 0) return;

			if(currentElement->id() != ElementID::Text && currentElement->id() != ElementID::Tspan &&
			   currentElement->id() != ElementID::TextPath && currentElement->id() != ElementID::Style)
			{
				return;
			}

			if(in_cdata)
			{
				buffer.assign(text);
			}
			else
			{
				decodeText(text, buffer);
			}

			if(currentElement->id() == ElementID::Style)
			{
				styleText.append(buffer);
			}
			else
			{
				auto node = std::make_unique<SVGTextNode>(this);
				node->setData(buffer);
				currentElement->addChild(std::move(node));
			}
		};

		// a comment may start before a CDATA section and end in it
		auto finishStyle = [&]
		{
			removeStyleComments(styleText);
			styleSheet.append(styleText);
			styleText.clear();
		};

		std::string_view input(data, length);
		if(length >= 3)
		{
			auto buffer = (const uint8_t*) (data);

			const auto c1 = buffer[0];
			const auto c2 = buffer[1];
			const auto c3 = buffer[2];
			if(c1 == 0xEF && c2 == 0xBB && c3 == 0xBF)
			{
				input.remove_prefix(3);
			}
		}

		while(!input.empty())
		{
			if(currentElement)
			{
				auto text = input.substr(0, input.find('<'));
				handleText(text, false);
				input.remove_prefix(text.length());
			}
			else
			{
				if(!skipOptionalSpaces(input))
				{
					break;
				}
			}

			const auto tagOffset = static_cast<int>(input.data() - data);
			if(!skipDelimiter(input, '<')) return false;

			if(skipDelimiter(input, '?'))
			{
				if(!readIdentifier(input, buffer)) return false;

				auto n = input.find("?>");
				if(n == std::string_view::npos) return false;

				input.remove_prefix(n + 2);
				continue;
			}

			if(skipDelimiter(input, '!'))
			{
				if(skipString(input, "--"))
				{
					auto n = input.find("-->");
					if(n == std::string_view::npos) return false;

					input.remove_prefix(n + 3);
					continue;
				}

				if(skipString(input, "[CDATA["))
				{
					auto n = input.find("]]>");
					if(n == std::string_view::npos) return false;

					handleText(input.substr(0, n), true);
					input.remove_prefix(n + 3);
					continue;
				}

				if(skipString(input, "DOCTYPE"))
				{
					while(!input.empty() && input.front() != '>')
					{
						if(input.front() == '[')
						{
							int depth = 1;
							input.remove_prefix(1);

							while(!input.empty() && depth > 0)
							{
								if(input.front() == '[')
									++depth;
								else if(input.front() == ']')
									--depth;

								input.remove_prefix(1);
							}
						}
						else
						{
							input.remove_prefix(1);
						}
					}

					if(!skipDelimiter(input, '>')) return false;

					continue;
				}

				return false;
			}

			if(skipDelimiter(input, '/'))
			{
				if(currentElement == nullptr && ignoring == 0) return false;
				if(!readIdentifier(input, buffer)) return false;

				if(ignoring == 0)
				{
					auto id = elementid(buffer);
					if(id != currentElement->id()) return false;

					if(id == ElementID::Style) finishStyle();

					currentElement = currentElement->parentElement();
					--depth;
				}
				else
				{
					--ignoring;
				}

				skipOptionalSpaces(input);
				if(!skipDelimiter(input, '>')) return false;

				continue;
			}

			if(!readIdentifier(input, buffer)) return false;

			SVGElement* element = nullptr;
			if(ignoring > 0)
			{
				++ignoring;
			}
			else
			{
				auto id = elementid(buffer);
				if(id == ElementID::Unknown || depth >= kMaxDepth)
				{
					ignoring = 1;
				}
				else
				{
					if(m_rootElement && currentElement == nullptr) return false;

					if(m_rootElement == nullptr)
					{
						if(id != ElementID::Svg) return false;

						m_rootElement = std::make_unique<SVGRootElement>(this);
						element = m_rootElement.get();
					}
					else
					{
						auto child = SVGElement::create(this, id);
						element = child.get();
						currentElement->addChild(std::move(child));
					}

					element->setSourceOffset(tagOffset);
				}
			}

			skipOptionalSpaces(input);
			while(readIdentifier(input, buffer))
			{
				skipOptionalSpaces(input);
				if(!skipDelimiter(input, '=')) return false;
				skipOptionalSpaces(input);

				if(input.empty() || !(input.front() == '\"' || input.front() == '\'')) return false;

				auto quote = input.front();
				input.remove_prefix(1);

				auto n = input.find(quote);
				if(n == std::string_view::npos) return false;

				auto id = PropertyID::Unknown;
				if(element != nullptr) id = propertyid(buffer);
				if(id != PropertyID::Unknown)
				{
					decodeText(input.substr(0, n), buffer);
					if(id == PropertyID::Style)
					{
						removeStyleComments(buffer);
						parseInlineStyle(buffer, element);
					}
					else
					{
						if(id == PropertyID::Id) m_rootElement->addElementById(buffer, element);
						element->setAttribute(0x1, id, buffer);
					}
				}

				input.remove_prefix(n + 1);
				skipOptionalSpaces(input);
			}

			if(skipDelimiter(input, '>'))
			{
				if(element != nullptr)
				{
					currentElement = element;
					++depth;
				}

				continue;
			}

			if(skipDelimiter(input, '/'))
			{
				if(!skipDelimiter(input, '>')) return false;

				if(ignoring > 0) --ignoring;
				continue;
			}

			return false;
		}

		if(m_rootElement == nullptr || ignoring > 0 || !input.empty()) return false;

		// a document cut off in its <style> is drawn too
		finishStyle();
		applyStyleSheet(styleSheet);
		m_rootElement->build();
		return true;
	}

	std::unique_ptr<Document> Document::create()
	{
		std::unique_ptr<Document> document(new Document);
		document->m_rootElement = std::make_unique<SVGRootElement>(document.get());
		return document;
	}

	void Document::finishBuild()
	{
		applyStyleSheet(m_builtStyleSheet);
		m_builtStyleSheet.clear();
		m_rootElement->build();
	}

	Element Element::appendChild(const std::string& tagName)
	{
		if(m_node == nullptr) return Element();

		auto id = elementid(tagName);
		if(id == ElementID::Unknown) return Element();

		auto parent = element();
		return Element(static_cast<SVGElement*>(parent->addChild(SVGElement::create(parent->document(), id))));
	}

	void Element::appendText(const std::string& text)
	{
		if(m_node == nullptr || text.empty()) return;

		auto parent = element();

		switch(parent->id())
		{
		case ElementID::Style:
		{
			std::string buffer(text);
			removeStyleComments(buffer);
			parent->document()->m_builtStyleSheet.append(buffer);
			break;
		}

		case ElementID::Text:
		case ElementID::Tspan:
		case ElementID::TextPath:
		{
			auto node = std::make_unique<SVGTextNode>(parent->document());
			node->setData(text);
			parent->addChild(std::move(node));
			break;
		}

		default:
			break;
		}
	}

	void Element::setMarkupAttribute(const std::string& name, const std::string& value)
	{
		if(m_node == nullptr) return;

		auto target = element();
		auto id = propertyid(name);
		if(id == PropertyID::Unknown) return;

		if(id == PropertyID::Style)
		{
			std::string buffer(value);
			removeStyleComments(buffer);
			parseInlineStyle(buffer, target);
			return;
		}

		if(id == PropertyID::Id) target->rootElement()->addElementById(value, target);
		target->setAttribute(0x1, id, value);
	}

	void Document::applyStyleSheet(const std::string& content)
	{
		auto rules = parseStyleSheet(content);
		if(!rules.empty())
		{
			std::sort(rules.begin(), rules.end());

			m_rootElement->transverse(
				[&rules](SVGElement* element)
				{
					for(const auto& rule : rules)
					{
						if(rule.match(element))
						{
							for(const auto& declaration : rule.declarations())
							{
								element->setAttribute(declaration.important ? 0x1000 : 0x10, declaration.id, declaration.value);
							}
						}
					}
				});
		}
	}

	ElementList Document::querySelectorAll(const std::string& content) const
	{
		auto selectors = parseQuerySelectors(content);
		if(selectors.empty()) return ElementList();

		ElementList elements;
		m_rootElement->transverse(
			[&](SVGElement* element)
			{
				for(const auto& selector : selectors)
				{
					if(matchSelector(selector, element))
					{
						elements.push_back(element);
						break;
					}
				}
			});

		return elements;
	}

} // namespace yurba::svg
