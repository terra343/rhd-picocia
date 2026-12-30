// Every fixed link on the page, and the board files Downloads lists.  The
// release values come from the newest GitHub Release (src/release.mjs).

const repo = 'https://github.com/theretroloft/rhd-picocia';

export const links = {
  repo,
  latest: `${repo}/releases/latest`,
  issues: `${repo}/issues`,
  reportFault: `${repo}/issues/new?template=report-a-fault.yml`,
  discord: 'https://discord.gg/tsAbuAfqf9',
  video: 'https://youtu.be/Vs3sHKurgzg',
  videoId: 'Vs3sHKurgzg',
  pcbway: 'https://www.pcbway.com/project/shareproject/PicoCIA_rev1_1_A_Modern_MOS_6526_CIA_Replacement_85de08a7.html',
  moreFunRetro: 'https://www.youtube.com/@MoreFunRetro',
  sodiumlightbaby: 'https://github.com/sodiumlb',
  theretroloft: 'https://github.com/theretroloft',
  oculaPivic: 'https://github.com/sodiumlb/ocula-pivic-firmware',
};

// The documents the page points to in the public repository.  The deploy
// fetches each one (scripts/check-built-site.mjs) and refuses the page while
// any is missing.
const repoFile = (path) => `${repo}/blob/main/${path}`;
export const repoFiles = {
  contributing: repoFile('CONTRIBUTING.md'),
  gettingStarted: repoFile('docs/getting-started.md'),
  cia: repoFile('docs/the-6526-cia.md'),
  testing: repoFile('docs/testing.md'),
  firmware: repoFile('firmware/README.md'),
  hardware: repoFile('hardware/README.md'),
  licence: repoFile('LICENCE.md'),
};

export const hardwareFiles = [
  ['Gerbers', 'picocia-rev-1-1-Gerber.zip'],
  ['Bill of materials', 'picocia-rev-1-1-BOM.csv'],
  ['Placement file', 'picocia-rev-1-1-PickAndPlace.csv'],
  ['Schematic', 'picocia-rev-1-1-Schematics.pdf'],
  ['EasyEDA project', 'picocia-rev-1-1-EasyEDAStd-Project.zip'],
];
