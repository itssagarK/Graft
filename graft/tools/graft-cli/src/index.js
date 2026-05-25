#!/usr/bin/env node

const { Command } = require('commander');
const chalk = require('chalk');
const fs = require('fs-extra');
const path = require('path');
const shell = require('shelljs');

const program = new Command();

program
  .name('graft')
  .description('Ultra-fast CLI for Graft Native Applications')
  .version('1.0.0');

program.command('create')
  .description('Scaffold a new Graft application')
  .argument('<name>', 'Project name')
  .option('-t, --template <template>', 'Template to use (react, svelte, vanilla)', 'vanilla')
  .action(async (name, options) => {
    console.log(chalk.cyan(`🌿 Creating Graft app: ${chalk.bold(name)}...`));
    
    const targetDir = path.join(process.cwd(), name);
    
    if (fs.existsSync(targetDir)) {
      console.error(chalk.red(`❌ Error: Directory ${name} already exists.`));
      process.exit(1);
    }

    try {
      // 1. Create directory structure
      await fs.ensureDir(targetDir);
      await fs.ensureDir(path.join(targetDir, 'src'));
      await fs.ensureDir(path.join(targetDir, 'assets'));
      
      // 2. Create basic graft.config.json
      const config = {
        applicationId: `com.graft.${name}`,
        version: "1.0.0",
        window: {
          title: name,
          width: 1024,
          height: 768,
          vibrancy: true
        },
        startUrl: "index.html"
      };
      
      await fs.writeJson(path.join(targetDir, 'graft.config.json'), config, { spaces: 2 });
      
      // 3. Create index.html
      const html = `<!DOCTYPE html>
<html>
<head>
  <title>${name}</title>
  <style>
    body { background: rgba(0,0,0,0.1); color: white; font-family: sans-serif; display: flex; align-items: center; justify-content: center; height: 100vh; overflow: hidden; }
    h1 { font-size: 3rem; text-shadow: 0 0 10px rgba(0,255,255,0.5); }
  </style>
</head>
<body>
  <h1>🌿 Hello from Graft</h1>
</body>
</html>`;
      await fs.writeFile(path.join(targetDir, 'index.html'), html);

      console.log(chalk.green(`\n✅ Success! Project ${name} created.`));
      console.log(chalk.yellow(`\nNext steps:`));
      console.log(chalk.white(`  cd ${name}`));
      console.log(chalk.white(`  graft dev`));

    } catch (err) {
      console.error(chalk.red(`❌ Failed to create project: ${err.message}`));
    }
  });

program.command('dev')
  .description('Launch the app in development mode')
  .action(() => {
    console.log(chalk.cyan('🚀 Starting Graft Development Server...'));
    // Logic to find graft.exe and launch with the current folder
    const graftPath = path.resolve(__dirname, '../../../build/graft/Release/graft.exe');
    
    if (!fs.existsSync(graftPath)) {
      console.error(chalk.red('❌ Could not find graft.exe. Have you built the project?'));
      return;
    }

    shell.exec(`"${graftPath}"`, (code) => {
      console.log(chalk.gray(`Graft exited with code ${code}`));
    });
  });

program.parse(process.argv);
