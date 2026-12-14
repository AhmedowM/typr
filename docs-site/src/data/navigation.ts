export interface NavItem {
  title: string;
  href: string;
}

export interface NavGroup {
  label: string;
  items: NavItem[];
}

export const navGroups: NavGroup[] = [
  {
    label: 'Getting Started',
    items: [
      { title: 'WASM Playground', href: '/play' },
      { title: 'Quickstart', href: '/getting-started/quickstart' },
      { title: 'Installation', href: '/getting-started/installation' },
    ],
  },
  {
    label: 'Guides',
    items: [
      { title: 'C++23 Library', href: '/guides/cpp-library' },
      { title: 'C11 ABI', href: '/guides/c-abi' },
      { title: 'WebAssembly', href: '/guides/wasm' },
      { title: 'Terminal UI', href: '/guides/tui' },
    ],
  },
  {
    label: 'Concepts',
    items: [
      { title: 'Architecture', href: '/concepts/architecture' },
    ],
  },
  {
    label: 'Reference',
    items: [
      { title: 'API Reference (Doxygen)', href: '/reference/api/' },
      { title: 'Downloads', href: '/download' },
    ],
  },
];
