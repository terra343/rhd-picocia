// Which issues the home page shows, and what it says about each.
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { all, isKnown, status, titleConfirmed } from '../src/issues.mjs';

const issue = (over = {}, ...labels) => ({ state: 'open', type: { name: 'Bug' }, labels: ['confirmed', ...labels].map((name) => ({ name })), ...over });
const labelled = { event: 'labeled', label: { name: 'confirmed' } };
const renamed = { event: 'renamed' };

test('only an open, confirmed bug shows', () => {
  assert.equal(isKnown(issue()), true);
  assert.equal(isKnown(issue({ state: 'closed' })), false);
  assert.equal(isKnown(issue({ type: { name: 'Feature' } })), false);
  assert.equal(isKnown(issue({ type: null })), false);
  assert.equal(isKnown(issue({ labels: [{ name: 'bug' }] })), false);
  assert.equal(isKnown(issue({ pull_request: {} })), false);
});

test('a title changed after it was confirmed is held back', () => {
  assert.equal(titleConfirmed([labelled]), true);
  assert.equal(titleConfirmed([renamed, labelled]), true);
  assert.equal(titleConfirmed([labelled, renamed]), false);
  assert.equal(titleConfirmed([labelled, renamed, labelled]), true);
  assert.equal(titleConfirmed([]), false);
  assert.equal(titleConfirmed([{ event: 'labeled', label: { name: 'fix ready' } }]), false);
});

test('a title changed after the hundredth event is still found', async () => {
  const events = [labelled, ...Array(99).fill({ event: 'subscribed' }), renamed];
  const read = async (url) => {
    const page = Number(new URL(url).searchParams.get('page'));
    return events.slice((page - 1) * 100, page * 100);
  };
  const got = await all('https://example.com/events', read);
  assert.equal(got.length, 101);
  assert.equal(titleConfirmed(got), false);
});

test('the labels decide the status', () => {
  assert.equal(status(issue()).word, "We're looking into it");
  assert.equal(status(issue({}, 'fix ready')).word, 'Fixed in the next version');
  assert.equal(status(issue({}, 'wontfix')).word, "We don't plan to change this");
});
