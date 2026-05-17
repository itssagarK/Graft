#!/usr/bin/env node

const fs = require('fs');
const path = require('path');
const { execSync } = require('child_process');

const CLI_VERSION = '1.0.0';

async function main() {
  const args = process.argv.slice(2);
  const command = args[0];

  // Check for version flag first
  if (args.includes('--version') || args.includes('-v')) {
    console.log(`graft-cli v${CLI_VERSION}`);
    return;
  }

  if (command === 'init' || !command) {
    await init();
  } else if (command === 'dev') {
    await runDev();
  } else if (command === 'package') {
    await packageApp();
  } else {
    console.error(`Unknown command: ${command}`);
    process.exit(1);
  }
}

async function init() {
  const args = process.argv.slice(3);
  let projectName = 'my-graft-app';
  let template = 'vanilla';

  for (let i = 0; i < args.length; i++) {
    if (args[i] === '--template' || args[i] === '-t') {
      template = args[i + 1];
      i++;
    } else if (!args[i].startsWith('-')) {
      projectName = args[i];
    }
  }

  const targetDir = path.join(process.cwd(), projectName);

  if (fs.existsSync(targetDir)) {
    console.error(`Error: Directory ${projectName} already exists.`);
    process.exit(1);
  }

  console.log(`🌿 Creating a new Graft app in ${targetDir} using ${template} template...`);

  const templateDir = path.join(__dirname, '..', 'templates', template);
  if (!fs.existsSync(templateDir)) {
    console.error(`Error: Template "${template}" not found.`);
    console.log('Available templates: vanilla, react-ts, vue-ts, svelte-ts');
    process.exit(1);
  }

  fs.mkdirSync(targetDir, { recursive: true });
  copyRecursive(templateDir, targetDir);

  try {
    execSync('git init', { cwd: targetDir, stdio: 'ignore' });
    console.log('✅ Initialized git repository.');
  } catch (e) {}

  console.log('\n🚀 Project created successfully!');
  console.log(`\nNext steps:\n  cd ${projectName}\n  npm install\n  npm run dev`);
}

async function runDev() {
  console.log('🌿 Starting Graft in development mode...');

  const configPath = path.join(process.cwd(), 'graft.config.json');
  let launchUrl = '';

  if (!fs.existsSync(configPath)) {
    console.log('💡 No project config found. Launching Graft Studio playground...');
    launchUrl = 'graft://studio';
  }

  // Find the graft binary
  const binaryPaths = [
    path.join(process.cwd(), 'bin', 'Release', 'graft.exe'),
    path.join(process.cwd(), 'bin', 'Debug', 'graft.exe'),
    path.join(process.cwd(), 'graft', 'bin', 'Release', 'graft.exe'),
    path.join(process.cwd(), 'graft', 'bin', 'Debug', 'graft.exe'),
    path.join(process.cwd(), 'build', 'graft', 'Release', 'graft.exe'),
    path.join(process.cwd(), 'build', 'graft', 'Debug', 'graft.exe'),
  ];

  let binaryPath = '';
  for (const p of binaryPaths) {
    if (fs.existsSync(p)) {
      binaryPath = p;
      break;
    }
  }

  if (!binaryPath) {
    console.error('Error: Graft binary not found. Please build the framework first.');
    console.log('Try: cmake -B build && cmake --build build --config Release');
    process.exit(1);
  }

  const args = launchUrl ? ['--url', launchUrl] : [];
  console.log(`🚀 Launching ${binaryPath} ${args.join(' ')}...`);
  try {
    const { spawn } = require('child_process');
    const child = spawn(binaryPath, args, {
      cwd: process.cwd(),
      stdio: 'inherit',
      detached: false
    });

    child.on('close', (code) => {
      console.log(`\n🌿 Graft process exited with code ${code}`);
    });
  } catch (e) {
    console.error('Failed to launch Graft:', e);
  }
}

async function packageApp() {
  console.log('📦 Preparing application for distribution...');

  const configPath = path.join(process.cwd(), 'graft.config.json');
  if (!fs.existsSync(configPath)) {
    console.error('Error: graft.config.json not found in current directory.');
    process.exit(1);
  }

  const config = JSON.parse(fs.readFileSync(configPath, 'utf8'));
  const appName = config.window?.title || 'GraftApp';
  const appId = config.applicationId || `com.graft.${appName.toLowerCase()}`;
  const version = config.version || '1.0.0';

  const issTemplate = `
[Setup]
AppId={{${appId}}}
AppName=${appName}
AppVersion=${version}
DefaultDirName={autopf}\\${appName}
DefaultGroupName=${appName}
OutputDir=dist
OutputBaseFilename=${appName}Setup
Compression=lzma
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "bin\\Release\\graft.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\\Release\\graft-updater.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\\Release\\graft-plugin-host.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\\Release\\WebView2Loader.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\\Release\\graft.config.json"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\\Release\\plugins\\*"; DestDir: "{app}\\plugins"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "bin\\Release\\app\\*"; DestDir: "{app}\\app"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "bin\\Release\\client\\*"; DestDir: "{app}\\client"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\\${appName}"; Filename: "{app}\\graft.exe"
Name: "{commondesktop}\\${appName}"; Filename: "{app}\\graft.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\\graft.exe"; Description: "{cm:LaunchProgram,${appName}}"; Flags: nowait postinstall skipifsilent
`;

  fs.writeFileSync('installer.iss', issTemplate.trim());
  console.log('✅ Generated installer.iss');
  console.log('\nNext steps:');
  console.log('  1. Ensure your app is built in Release mode (cmake --build build --config Release)');
  console.log('  2. Run Inno Setup Compiler: iscc installer.iss');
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

main().catch(console.error);
