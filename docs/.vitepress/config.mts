import { defineConfig } from 'vitepress'

export default defineConfig({
  title: 'DOONOS',
  description: 'C++ platform research and implementation for VEX V5',
  base: '/DOONOS/',
  cleanUrls: true,
  appearance: true,
  themeConfig: {
    nav: [
      { text: 'Getting started', link: '/getting-started' },
      { text: 'Architecture', link: '/architecture' },
      { text: 'Comparisons', link: '/comparisons' },
      { text: 'Deployment', link: '/DEPLOYMENT' }
    ],
    sidebar: [
      {
        text: 'Documentation',
        items: [
          { text: 'Overview', link: '/' },
          { text: 'Getting started', link: '/getting-started' },
          { text: 'Architecture', link: '/architecture' },
          { text: 'Comparison', link: '/comparisons' },
          { text: 'Telemetry', link: '/TELEMETRY' },
          { text: 'Tuning and simulation', link: '/TUNING-SIMULATION' }
        ]
      },
      {
        text: 'Implementation',
        items: [
          { text: 'API coverage', link: '/API-COVERAGE' },
          { text: 'Execution model', link: '/EXECUTION-MODEL' },
          { text: 'Hardware validation', link: '/HARDWARE-VALIDATION' },
          { text: 'Deployment research', link: '/DEPLOYMENT' }
        ]
      }
    ],
    socialLinks: [],
    search: {
      provider: 'local'
    },
    footer: {
      message: 'DOONOS is a research prototype. It is not a verified VEXos runtime.',
      copyright: 'DOONOS'
    }
  }
})
