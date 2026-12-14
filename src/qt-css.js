import { generate, lexer, parse } from 'css-tree';
import { tags } from './elements.js';
const pseudoStates = new Map([['hover', 'hover'], ['focus', 'focus'], ['active', 'pressed']]);
const properties = new Set([
  'color', 'background-color', 'font-family', 'font-size', 'font-style', 'font-weight',
  'border', 'border-width', 'border-style', 'border-color', 'border-radius',
  'padding', 'padding-top', 'padding-right', 'padding-bottom', 'padding-left',
  'margin', 'margin-top', 'margin-right', 'margin-bottom', 'margin-left',
  'min-width', 'max-width', 'min-height', 'max-height', 'text-align',
]);
const identifier = /^[a-z_-][a-z0-9_-]*$/i;

export function toQtStyleSheet(css, filename = 'stylesheet') {
  let ast;
  try {
    ast = parse(css, { onParseError: (error) => { throw error; } });
  } catch (error) {
    throw new Error(`${filename}: ${error.message}`);
  }

  function unsupported(node) {
    throw new Error(`${filename}: unsupported Qt CSS: ${generate(node)}`);
  }

  function selector(node) {
    if (node.children.size === 1 && node.children.first.type === 'TypeSelector' && node.children.first.name === 'window') {
      return 'QWidget#appRoot';
    }
    let type = '*';
    let qualifiers = '';
    let states = '';
    let path = '#appRoot ';
    for (const part of node.children) {
      if (part.type === 'Combinator' && (part.name === ' ' || part.name === '>')) {
        path += type + qualifiers + states + (part.name === '>' ? ' > ' : ' ');
        type = '*';
        qualifiers = states = '';
      } else if (part.type === 'TypeSelector' && (tags.has(part.name) || part.name === '*')) {
        // Distinguish tags that share a Qt class, e.g. h1, p and label.
        type = part.name === '*' ? '*' : `*[htmlTag="${part.name}"]`;
      } else if (part.type === 'PseudoClassSelector' && part.name === 'where') {
        // Svelte scopes subsequent compound selectors with :where(.svelte-...).
        const scope = /^:where\(\.(svelte-[a-z0-9_-]+)\)$/i.exec(generate(part));
        if (!scope) unsupported(part);
        qualifiers += `[cssClasses~="${scope[1]}"]`;
      } else if (part.type === 'AttributeSelector' && part.name.name === 'type' &&
          part.matcher === '=' && !part.flags) {
        const value = part.value.value ?? part.value.name;
        if (!identifier.test(value)) unsupported(part);
        qualifiers += `[htmlType="${value}"]`;
      } else if (part.type === 'ClassSelector' && identifier.test(part.name)) {
        qualifiers += `[cssClasses~="${part.name}"]`;
      } else if (part.type === 'IdSelector' && identifier.test(part.name)) {
        qualifiers += `#${part.name}`;
      } else if (part.type === 'PseudoClassSelector' && !part.children && pseudoStates.has(part.name)) {
        states += `:${pseudoStates.get(part.name)}`;
      } else {
        unsupported(part.type === 'Combinator' ? node : part);
      }
    }
    return `${path}${type}${qualifiers}${states}`;
  }

  function declaration(node) {
    if (node.type !== 'Declaration' || node.important || !properties.has(node.property) ||
        !lexer.matchProperty(node.property, node.value).matched) {
      unsupported(node);
    }
    // Qt's stylesheet parser does not implement browser units, math, or CSS variables.
    for (const token of node.value.children) {
      if (token.type === 'Dimension' && (token.unit === 'px' || token.unit === 'pt')) continue;
      if (['Identifier', 'Hash', 'Number', 'String'].includes(token.type)) continue;
      unsupported(node);
    }
    return `${generate(node)};`;
  }

  return Array.from(ast.children, (rule) => {
    if (rule.type !== 'Rule' || rule.prelude.type !== 'SelectorList') unsupported(rule);
    const selectors = Array.from(rule.prelude.children, selector).join(', ');
    const declarations = Array.from(rule.block.children, declaration).join(' ');
    return `${selectors} { ${declarations} }`;
  }).join('\n');
}
