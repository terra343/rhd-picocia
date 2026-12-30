// The CIAgnostics guide's pages, in order, read from src/guide/pages.html:
// { id, slug, path, group, title, lead, body } for src/pages/ciagnostics/[...page].astro.
import source from './guide/pages.html?raw';

const sections = [...source.matchAll(/<section id="([^"]+)" data-slug="([^"]*)" data-group="([^"]+)">\s*<h1>(.*?)<\/h1>([\s\S]*?)<\/section>/g)];
const pathOf = Object.fromEntries(sections.map(([, id, slug]) => [id, `/ciagnostics/${slug ? `${slug}/` : ''}`]));

export const pages = sections.map(([, id, slug, group, title, body]) => ({
  id,
  slug,
  path: pathOf[id],
  group,
  title,
  lead: body.match(/<p class="lead">(.*?)<\/p>/)[1].replace(/<[^>]*>/g, ''),
  body: body
    .replace(/href="#([^"]+)"/g, (_, to) => {
      if (!pathOf[to]) throw new Error(`guide: ${id} links to #${to}, which isn't a page`);
      return `href="${pathOf[to]}"`;
    })
    .replace(/src="([^"/]+)"/g, 'src="/media/ciagnostics/$1"'),
}));

export const groups = [...new Set(pages.map((p) => p.group))].map((name) => ({ name, pages: pages.filter((p) => p.group === name) }));
