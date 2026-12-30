// The built page carries the README's approved wording word for word, in the
// README's section order.  Run after `npm run build`.
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import { test } from 'node:test';
import { parse } from 'node-html-parser';

const built = new URL('../dist/index.html', import.meta.url);
const ready = existsSync(built);
const doc = ready ? parse(readFileSync(built, 'utf8')) : null;
const text = (el) => el.textContent.replace(/\s+/g, ' ').trim();
const texts = (sel) => doc.querySelectorAll(sel).map(text);

const APPROVED = {
  title: 'PicoCIA: a modern replacement for the MOS 6526 CIA',
  description: 'PicoCIA is a modern, open-source replacement for the MOS 6526 CIA chip: what it is, how it works, the firmware and the board design files.',
  h1: 'A modern replacement for the MOS 6526 CIA',
  hero: [
    "The 6526 CIA connects a machine to the world around it. A damaged or worn-out chip needs replacing, and originals aren't getting any easier to find. PicoCIA solves that problem by recreating the 6526 using modern, inexpensive components.",
    "PicoCIA is an open source project, so you can build your own and contribute to its ongoing development.",
  ],
  heroButtons: ['Find out more', 'Downloads', 'GitHub', 'Discord'],
  alt: 'Two PicoCIA Rev 1.1 boards on a wooden workbench: red boards with the PicoCIA logo, a Raspberry Pi chip, a USB-C socket and pins along each side.',
  // The README's sections, with the video before them and Downloads after
  // 'Getting one going'.  [VERSION] is the release's, as Downloads gives it.
  sections: [
    ['Watch the introduction', ["Lee at More Fun Retro repairs a lot of C64s, and a dead CIA chip is often the point where one gets stripped for parts instead. That's what sparked his challenge, and his introduction video tells the story so far. Over to you, Lee!", 'Watch on YouTube']],
    ['What the CIA does', [
      "CIA stands for Complex Interface Adapter, and it's the chip that connects a computer to the world around it. It has two ports for things like keys, joysticks and cables, two timers, a clock with an alarm and a serial port. A lot of software depends on those timers, so when a CIA fails, the machine is in trouble.",
      "There's a lot more about the chip, and how to tell the old ones from the new, in the 6526 Complex Interface Adapter.",
    ]],
    ["Where it works, and where we're going next", [
      'Several Commodore machines use the MOS 6526, or a very close relative.',
      "Commodore 64: PicoCIA works here today, and it's the machine we test in. You can replace either of its two CIAs, or both.",
      "Commodore 128: it has two of the same chips, so PicoCIA should work in C64 mode, and in C128 mode at the normal 1 MHz speed. We haven't tested it yet, and we're less sure about the 2 MHz FAST mode, so please let us know how you get on.",
      "Commodore Amiga 500: please don't fit PicoCIA in one yet. The Amiga's chip is the 8520, which has the same pins but talks to the computer with different timing, and has a simple counter where the 6526 has a clock. The C64 firmware won't answer the Amiga, and it pulls on the reset line as it starts up. Work has started on a version for the 8520.",
      "Commodore 1571: the pins are the same here too, but the drive can run its CIA at 2 MHz, which is too fast for the C64 firmware. It only uses a few of the chip's functions, so we think a cut-down firmware for the stand-alone 1571 is possible.",
      'Commodore 1581: this one uses the 8520, so it will follow once the Amiga version is finished.',
    ]],
    ['Getting one going', [
      "If your CIAs are in sockets, this is a fairly quick job. If they're soldered in, the old chip has to be desoldered first, and that takes a lot more care.",
      'Order a v1.1 board through our PCBWay shared project, or send the design files to your favourite PCB supplier.',
      "Download the latest firmware, which is v[VERSION] for the Commodore 64, and copy it onto the board over USB. It's easiest to do this before the board goes into your machine.",
      'Take the old chip out and fit PicoCIA in its place.',
      "Getting started has more in-depth instructions.",
    ]],
    ['CIAgnostics', [
      "CIAgnostics is our own test cartridge for the Commodore 64, and it checks both CIAs. To run it, you'll need a cartridge that can run other cartridges, such as a Kung Fu Flash. How to use CIAgnostics covers running it and reading the results.",
    ]],
    ['Downloads', [
      /^The latest PicoCIA firmware for the Commodore 64: version .+, released [^.]+\.$/,
      'Fitting two? Flash each one separately, with the same file.',
      'The design files for the PicoCIA v1.1 board: Gerbers, the bill of materials, the placement file, the schematic and the EasyEDA project.',
      'If you upload the Gerbers yourself, select a 4-layer board. We recommend a lead-free HASL finish.',
    ]],
    ["What's on the board", [
      "The main chip is a Raspberry Pi RP2354B, which is from the same family as the one on a Raspberry Pi Pico 2. A 6526 has separate circuits for its ports, timers, clock and interrupts. On PicoCIA, the firmware does the work of all of them, in step with the machine's own clock.",
      "PicoCIA can use the timing of the original 6526 or the later 8521. It's set to the original to begin with, and you can change either socket from CIAgnostics.",
      "PicoCIA takes its power from the machine through the socket. The USB-C connector and the button are only there for putting firmware on it, and it doesn't use USB at all once it's running. You can update it without taking it out, as long as the machine is off.",
      "The source code is in the firmware folder, if you'd like to build it yourself. As PicoCIA is open source you can change it, and you're welcome to. It helps to know before you start that the firmware is very sensitive to timing. Even a small change can move other code to a different place in memory, and that alone can stop a PicoCIA from working correctly, so it's worth testing each change properly and in isolation. We're happy to help and advise, and there's more in how to contribute.",
    ]],
    ['How PicoCIA has been tested', [
      "PicoCIA has had a lot of testing, and it started before there was any firmware. We listened first, by measuring how the original chips behave inside a C64. Then we built something, tested it, learned from it and went round again, and that's still how we work.",
      "There's more information in how we test.",
    ]],
    // The issues themselves come from GitHub; test/issues.test.mjs covers them.
    ['Questions, faults and ideas', [
      "PicoCIA has its own channel on the Retro Hardware Discord. It's the best place to ask questions, find out more about how it works, or suggest a change you'd like to see become part of PicoCIA.",
      "If you've found a fault, please open an issue so that it doesn't get lost.",
      "These are the faults we've confirmed but haven't released a fix for. Each one links to GitHub, where you can read more, or tell us you've seen it too.",
      /^Updated from GitHub on \d{1,2} [A-Z][a-z]+ \d{4}\.$/,
    ]],
    ['Credits', [
      "More Fun Retro set the challenge that started the project. sodiumlightbaby designed the board. theretroloft writes and tests the firmware. PicoCIA builds on the approach of PIVIC and OCULA, sodiumlightbaby's replacements for the VIC-20's video chip and the Oric's ULA.",
    ]],
    ['Licence', [
      'The firmware and the board are BSD-3-Clause and the documentation is CC BY 4.0, so you can change PicoCIA, and make and sell your own boards. The PicoCIA name and logo aren\'t part of that. You may use them for an unmodified PicoCIA that isn\'t for profit, such as a group buy for your retro community. If you\'ve changed it, or you\'re selling it for profit, you may say that it\'s "based on PicoCIA" or "compatible with PicoCIA", but you may not call it PicoCIA, or use a name or logo that could be mistaken for it.',
      'Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord). The full wording is in LICENCE.md.',
    ]],
  ],
  downloadsHeadings: ['Firmware', 'Flashing the firmware', 'Hardware'],
  flashing: [
    "If PicoCIA is already fitted, turn the machine off, and keep it off until you've finished.",
    'Hold down the BOOTSEL button on the PicoCIA while you plug it into your computer with a USB cable. A drive called RP2350 appears.',
    "Copy the .uf2 file onto that drive. The drive disappears when it's done.",
    "Unplug the USB cable. PicoCIA is ready to fit, or if it's already in the machine, you can turn that back on.",
  ],
  tableHead: ['Design file', 'File name'],
  tableRows: [
    ['Gerbers', 'picocia-rev-1-1-Gerber.zip'],
    ['Bill of materials', 'picocia-rev-1-1-BOM.csv'],
    ['Placement file', 'picocia-rev-1-1-PickAndPlace.csv'],
    ['Schematic', 'picocia-rev-1-1-Schematics.pdf'],
    ['EasyEDA project', 'picocia-rev-1-1-EasyEDAStd-Project.zip'],
  ],
  nav: ['About', 'Where it works', 'Getting one going', 'Downloads', 'Testing', 'Community', 'GitHub'],
  footer: ['GitHub', 'Discord', 'YouTube', 'Firmware and hardware: BSD-3-Clause. Documentation: CC BY 4.0.'],
};

test('the page has been built', { skip: !ready && 'run npm run build first' }, () => assert.ok(ready));

test('title, description, heading and hero match', { skip: !ready }, () => {
  assert.equal(text(doc.querySelector('title')), APPROVED.title);
  assert.equal(doc.querySelector('meta[name=description]').getAttribute('content'), APPROVED.description);
  assert.equal(text(doc.querySelector('h1')), APPROVED.h1);
  assert.deepEqual(texts('.hero p'), APPROVED.hero);
  assert.deepEqual(texts('.hero .button'), APPROVED.heroButtons);
  assert.equal(doc.querySelector('.hero-photo img').getAttribute('alt'), APPROVED.alt);
});

test('sections come in the approved order with the approved words', { skip: !ready }, () => {
  const sheets = doc.querySelectorAll('main > section.sheet');
  assert.deepEqual(sheets.map((s) => text(s.querySelector('h2'))), APPROVED.sections.map(([h]) => h));
  const version = text(doc.querySelector('#downloads .sheet-body > p')).match(/version (.+), released/)[1];
  sheets.forEach((s, i) => {
    const [heading, want] = APPROVED.sections[i];
    // Paragraphs and list items, in the order they are read; Downloads' steps
    // have their own test.
    const lists = ['Downloads', 'Questions, faults and ideas'].includes(heading) ? [] : ['OL', 'UL'];
    const got = s.querySelector('.sheet-body').children.flatMap((el) => (el.tagName === 'P' ? [text(el)] : lists.includes(el.tagName) ? el.children.map(text) : [])).filter((t) => heading !== 'Questions, faults and ideas' || !["There aren't any at the moment.", '[KNOWN ISSUES]'].includes(t));
    assert.equal(got.length, want.length, heading);
    want.forEach((w, j) => (w instanceof RegExp ? assert.match(got[j], w) : assert.equal(got[j], w.replace('[VERSION]', version))));
  });
});

test('known issues are under Questions, faults and ideas', { skip: !ready }, () => {
  assert.deepEqual(texts('#community h3'), ['Known issues']);
  assert.equal(doc.querySelector('#known-issues').tagName, 'H3');
});

test('where it works is split into Today and Roadmap', { skip: !ready }, () => {
  assert.deepEqual(texts('#where-it-works h3'), ['Today', 'Roadmap']);
});

test('downloads carry the Download and PCBWay buttons, CIAgnostics its own, and the five design files', { skip: !ready }, () => {
  const dl = doc.querySelector('#downloads');
  assert.deepEqual(dl.querySelectorAll('h3').map(text), APPROVED.downloadsHeadings);
  assert.deepEqual(dl.querySelectorAll('ol > li').map(text), APPROVED.flashing);
  assert.deepEqual(dl.querySelectorAll('.button').map(text), ['Download', 'Order from PCBWay']);
  assert.ok(dl.querySelector('.button').classList.contains('primary'));
  assert.deepEqual(dl.querySelectorAll('th').map(text), APPROVED.tableHead);
  assert.deepEqual(dl.querySelectorAll('tbody tr').map((r) => r.querySelectorAll('td').map(text)), APPROVED.tableRows);
  // Each link is the file on the public repository's release, or a
  // placeholder that check-built-site refuses to deploy.
  const RELEASE = /^https:\/\/github\.com\/theretroloft\/rhd-picocia\/releases\/download\/[^/]+\//;
  for (const r of dl.querySelectorAll('tbody tr')) {
    const href = r.querySelector('a').getAttribute('href');
    if (href !== '[HARDWARE URL]') assert.equal(href.replace(RELEASE, ''), text(r.querySelector('code')), href);
  }
  const uf2 = dl.querySelector('.button').getAttribute('href');
  if (uf2 !== '[UF2 URL]') assert.match(uf2, new RegExp(RELEASE.source + '[^/]+\\.uf2$'));
  const crt = doc.querySelector('#ciagnostics .button').getAttribute('href');
  if (crt !== '[CRT URL]') assert.match(crt, new RegExp(RELEASE.source + '[^/]+\\.crt$'));
});

test('header and footer links', { skip: !ready }, () => {
  for (const nav of doc.querySelectorAll('header nav')) assert.deepEqual(nav.querySelectorAll('a').map(text), APPROVED.nav);
  assert.equal(doc.querySelector('.menu summary').textContent.trim(), 'Menu');
  assert.deepEqual([...doc.querySelectorAll('.footer a').map(text), text(doc.querySelector('.footer .licence'))], APPROVED.footer);
});

test('every link goes where the brief says', { skip: !ready }, () => {
  const want = {
    GitHub: 'https://github.com/theretroloft/rhd-picocia',
    Discord: 'https://discord.gg/tsAbuAfqf9',
    'Retro Hardware Discord': 'https://discord.gg/tsAbuAfqf9',
    YouTube: 'https://youtu.be/Vs3sHKurgzg',
    'Watch on YouTube': 'https://youtu.be/Vs3sHKurgzg',
    'the 6526 Complex Interface Adapter': 'https://github.com/theretroloft/rhd-picocia/blob/main/docs/the-6526-cia.md',
    'How to use CIAgnostics': '/ciagnostics/',
    About: '#about',
    'Where it works': '#where-it-works',
    'Getting one going': '#getting-one-going',
    Downloads: '#downloads',
    Testing: '#testing',
    Community: '#community',
    'Find out more': '#about',
    'Order from PCBWay': 'https://www.pcbway.com/project/shareproject/PicoCIA_rev1_1_A_Modern_MOS_6526_CIA_Replacement_85de08a7.html',
    'PCBWay shared project': 'https://www.pcbway.com/project/shareproject/PicoCIA_rev1_1_A_Modern_MOS_6526_CIA_Replacement_85de08a7.html',
    'latest firmware': 'https://github.com/theretroloft/rhd-picocia/releases/latest',
    'open an issue': 'https://github.com/theretroloft/rhd-picocia/issues',
    'Report a fault': 'https://github.com/theretroloft/rhd-picocia/issues/new?template=report-a-fault.yml',
    'design files': 'https://github.com/theretroloft/rhd-picocia/blob/main/hardware/README.md',
    'Getting started': 'https://github.com/theretroloft/rhd-picocia/blob/main/docs/getting-started.md',
    'how we test': 'https://github.com/theretroloft/rhd-picocia/blob/main/docs/testing.md',
    firmware: 'https://github.com/theretroloft/rhd-picocia/blob/main/firmware/README.md',
    'how to contribute': 'https://github.com/theretroloft/rhd-picocia/blob/main/CONTRIBUTING.md',
    'LICENCE.md': 'https://github.com/theretroloft/rhd-picocia/blob/main/LICENCE.md',
    'More Fun Retro': 'https://www.youtube.com/@MoreFunRetro',
    sodiumlightbaby: 'https://github.com/sodiumlb',
    theretroloft: 'https://github.com/theretroloft',
    'PIVIC and OCULA': 'https://github.com/sodiumlb/ocula-pivic-firmware',
  };
  const seen = new Set();
  for (const a of doc.querySelectorAll('a')) {
    const label = text(a);
    if (label in want) {
      assert.equal(a.getAttribute('href'), want[label], label);
      seen.add(label);
    }
  }
  assert.deepEqual([...seen].sort(), Object.keys(want).sort());
  const iframe = doc.querySelector('.video iframe');
  assert.equal(iframe.getAttribute('src'), 'https://www.youtube-nocookie.com/embed/Vs3sHKurgzg');
  assert.equal(iframe.getAttribute('loading'), 'lazy');
  assert.equal(iframe.getAttribute('title'), 'PicoCIA introduction, by More Fun Retro');
  assert.doesNotMatch(iframe.getAttribute('src'), /autoplay/);
});

test('search engines and link previews get the approved title, description and photo', { skip: !ready }, () => {
  const meta = (k) => doc.querySelector(`meta[property="${k}"], meta[name="${k}"]`)?.getAttribute('content');
  assert.equal(doc.querySelector('link[rel=canonical]').getAttribute('href'), 'https://picocia.com/');
  assert.equal(meta('og:title'), APPROVED.title);
  assert.equal(meta('og:description'), APPROVED.description);
  assert.equal(meta('og:url'), 'https://picocia.com/');
  assert.equal(meta('og:image'), 'https://picocia.com/media/picocia-rev-1-1-boards.jpg');
  assert.equal(meta('og:image:alt'), APPROVED.alt);
  assert.equal(meta('twitter:card'), 'summary_large_image');
  const ld = JSON.parse(doc.querySelector('script[type="application/ld+json"]').textContent);
  assert.deepEqual([ld['@type'], ld.name, ld.url, ld.description], ['WebSite', 'PicoCIA', 'https://picocia.com/', APPROVED.description]);
  assert.equal(doc.querySelector('link[rel=icon]').getAttribute('href'), '/favicon.svg');
  for (const words of ['MOS', '6526', 'CIA', 'replacement', 'C64', 'Commodore 64']) assert.match(text(doc.querySelector('body')) + APPROVED.title, new RegExp(words), words);
});
