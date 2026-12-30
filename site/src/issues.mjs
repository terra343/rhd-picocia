// The Known issues section, read at build time from the public repository's
// issues: open, of type Bug, with the "confirmed" label, which only people
// with access to the repository can add.  A title changed after that label
// was added is held back until someone removes the label and adds it again,
// because whoever reported an issue can edit its title.  If the issues can't
// be read, the value is null and the page keeps a [PLACEHOLDER], which
// scripts/check-built-site.mjs refuses to deploy.
//
// PICOCIA_ISSUES_FILE names a JSON file to read instead, for a review build.
import { readFileSync } from 'node:fs';
import { links } from './site.mjs';

const API = `https://api.github.com/repos/${new URL(links.repo).pathname.slice(1)}/issues`;

const get = async (url) => {
  const headers = { accept: 'application/vnd.github+json', 'user-agent': 'picocia-site-build' };
  if (process.env.GITHUB_TOKEN) headers.authorization = `Bearer ${process.env.GITHUB_TOKEN}`;
  const res = await fetch(url, { headers });
  if (!res.ok) throw new Error(`HTTP ${res.status}`);
  return res.json();
};

// Every page of a list: a title change on a later page must not be missed.
export const all = async (url, read = get) => {
  const items = [];
  for (let page = 1; ; page += 1) {
    const got = await read(`${url}${url.includes('?') ? '&' : '?'}per_page=100&page=${page}`);
    items.push(...got);
    if (got.length < 100) return items;
  }
};

const names = (issue) => issue.labels.map((l) => l.name);

export const isKnown = (issue) => !issue.pull_request && issue.state === 'open' && issue.type?.name === 'Bug' && names(issue).includes('confirmed');

// True only if the events show the label being added, and no title change since.
export const titleConfirmed = (events) => {
  const labelled = events.findLastIndex((e) => e.event === 'labeled' && e.label?.name === 'confirmed');
  return labelled >= 0 && events.findLastIndex((e) => e.event === 'renamed') < labelled;
};

export const status = (issue) => {
  if (names(issue).includes('fix ready')) return { word: 'Fixed in the next version', tone: 'ok' };
  if (names(issue).includes('wontfix')) return { word: "We don't plan to change this", tone: 'plain' };
  return { word: "We're looking into it", tone: 'wip' };
};

async function known() {
  if (process.env.PICOCIA_ISSUES_FILE) return JSON.parse(readFileSync(process.env.PICOCIA_ISSUES_FILE, 'utf8')).filter(isKnown);
  try {
    const open = (await all(`${API}?state=open&labels=confirmed&sort=created&direction=asc`)).filter(isKnown);
    const kept = [];
    for (const issue of open) {
      if (titleConfirmed(await all(`${API}/${issue.number}/events`))) kept.push(issue);
      else console.warn(`issues: #${issue.number} held back, its title may have changed since it was confirmed`);
    }
    return kept;
  } catch (e) {
    console.warn(`issues: can't read the public repository's issues (${e.message}); Known issues keeps its placeholder`);
    return null;
  }
}

export const issues = (await known())?.map((i) => ({ number: i.number, title: i.title, url: i.html_url, status: status(i) })) ?? null;
export const updated = new Intl.DateTimeFormat('en-GB', { day: 'numeric', month: 'long', year: 'numeric', timeZone: 'Europe/London' }).format(new Date());
