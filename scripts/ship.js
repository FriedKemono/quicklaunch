// `npm run ship` commits, pushes and tags v<version from mod.json>. The tag starts the release build on GitHub.
const { execSync } = require('child_process');
const fs = require('fs');
const path = require('path');
const root = path.join(__dirname, '..');
const read = (f) => JSON.parse(fs.readFileSync(path.join(root, f), 'utf8'));
const run = (cmd) => { console.log(`> ${cmd}`); execSync(cmd, { stdio: 'inherit', cwd: root }); };
const out = (cmd) => { try { return execSync(cmd, { encoding: 'utf8', cwd: root, stdio: ['ignore', 'pipe', 'ignore'] }).trim(); } catch { return ''; } };

const version = String(read('mod.json').version).replace(/^v/, '');
const tag = `v${version}`;
const url = read('package.json').repository;

try {
  // a freshly extracted folder has no .git: connect it to the repo, taking on any history already there
  if (!fs.existsSync(path.join(root, '.git'))) run('git init');
  const current = out('git remote get-url origin');
  if (!current) run(`git remote add origin ${url}`);
  else if (current !== url) run(`git remote set-url origin ${url}`);
  run('git fetch origin --tags');
  if (!out('git rev-parse --abbrev-ref --symbolic-full-name @{u}')) {
    run('git symbolic-ref HEAD refs/heads/main');
    if (out('git rev-parse --verify origin/main')) run('git reset origin/main');
  }

  if (out(`git tag -l ${tag}`)) {
    console.error(`\nVersion ${version} was already released. Raise "version" in mod.json, then run this again.`);
    process.exit(1);
  }

  run('git add -A');
  if (out('git status --porcelain')) run(`git commit -m "Version ${version}"`);
  run('git push -u origin main');
  run(`git tag ${tag}`);
  run(`git push origin ${tag}`);
  console.log(`\nDone. Release ${tag} is building on GitHub (see the Actions tab).`);
} catch {
  console.error('\nStopped. The git message above says why.');
  process.exit(1);
}
