#!/usr/bin/env node

const fs = require('fs');
const path = require('path');
const { execSync } = require('child_process');

async function init() {
  const projectName = process.argv[2] || 'my-graft-app';
  const targetDir = path.join(process.cwd(), projectName);

  if (fs.existsSync(targetDir)) {
    console.error(`Error: Directory ${projectName} already exists.`);
    process.exit(1);
  }

  console.log(`🌿 Creating a new Graft app in ${targetDir}...`);

  // 1. Create directory
  fs.mkdirSync(targetDir, { recursive: true });

  // 2. Define Template (Hardcoded for now: Vanilla)
  const templateDir = path.join(__dirname, '..', 'templates', 'vanilla');
  
  // 3. Copy Template Files
  copyRecursive(templateDir, targetDir);

  // 4. Initialize git
  try {
    execSync('git init', { cwd: targetDir, stdio: 'ignore' });
    console.log('✅ Initialized git repository.');
  } catch (e) {}

  console.log('\n🚀 Project created successfully!');
  console.log(`\nNext steps:\n  cd ${projectName}\n  npm install\n  npm run dev`);
}

function copyRecursive(src, dest) {
  const stats = fs.statSync(src);
  if (stats.isDirectory()) {
    if (!fs.existsSync(dest)) fs.mkdirSync(dest);
    fs.readdirSync(src).forEach(childItemName => {
      copyRecursive(path.join(src, childItemName), path.join(dest, childItemName));
    });
  } else {
    fs.copyFileSync(src, dest);
  }
}

init().catch(console.error);
