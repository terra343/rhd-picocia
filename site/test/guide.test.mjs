// The built CIAgnostics guide has every page of src/guide/pages.html, in
// order, joined up by its contents list and its Previous and Next links.
// Run after `npm run build`.
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import { test } from 'node:test';
import { parse } from 'node-html-parser';

const TITLES = ['Start CIAgnostics', 'Run the tests', 'Read the results', 'Change the timing or the LED', 'Fit the plugs', 'Run one test', "If something's BAD", 'What each test checks'];
const ready = existsSync(new URL('../dist/index.html', import.meta.url));
const load = (path) => parse(readFileSync(new URL(`../dist${path}index.html`, import.meta.url), 'utf8'));
const text = (el) => el.textContent.replace(/\s+/g, ' ').trim();

test('the guide has its eight pages, each with the whole contents list', { skip: !ready }, () => {
  const links = load('/ciagnostics/').querySelectorAll('.side a');
  assert.deepEqual(links.map(text), TITLES);
  const paths = links.map((a) => a.getAttribute('href'));
  const sitemap = readFileSync(new URL('../dist/sitemap.xml', import.meta.url), 'utf8');
  paths.forEach((path, i) => {
    const doc = load(path);
    assert.equal(text(doc.querySelector('h1')), TITLES[i], path);
    for (const list of ['.side a', '.pick a']) assert.deepEqual(doc.querySelectorAll(list).map((a) => a.getAttribute('href')), paths, path);
    assert.deepEqual(doc.querySelectorAll('.side [aria-current=page]').map(text), [TITLES[i]]);
    assert.deepEqual(doc.querySelectorAll('.pn a').map((a) => a.getAttribute('href')), [paths[i - 1], paths[i + 1]].filter(Boolean), path);
    assert.equal(doc.querySelector('link[rel=canonical]').getAttribute('href'), `https://picocia.com${path}`);
    assert.ok(sitemap.includes(`<loc>https://picocia.com${path}</loc>`), `${path} is in the sitemap`);
    for (const a of doc.querySelectorAll('header nav a')) assert.match(a.getAttribute('href'), /^(\/#|https:)/);
  });
});
