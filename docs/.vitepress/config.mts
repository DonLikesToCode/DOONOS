import { defineConfig } from 'vitepress'

export default defineConfig({
  title: 'DOONOS',
  description: 'C++ robot APIs, control systems, and runtime tools',
  base: '/DOONOS/',
  cleanUrls: true,
  appearance: true,
  themeConfig: {
    nav: [
      { text: 'Guide', link: '/getting-started' },
      { text: 'API reference', link: '/api/' }
    ],
    sidebar: [
      {
        text: 'Guide',
        items: [
          { text: 'Overview', link: '/' },
          { text: 'Getting started', link: '/getting-started' },
          { text: 'Architecture', link: '/architecture' }
        ]
      },
      {
        text: 'API reference',
        items: [
          { text: 'API overview', link: '/api/' },
          { text: 'PID and control', link: '/api/pid' },
          { text: 'Motors', link: '/api/motors' },
          { text: '3-wire and triggers', link: '/api/three-wire' },
          { text: 'Sensors and peripherals', link: '/api/sensors' },
          { text: 'Telemetry and simulation', link: '/api/telemetry' },
          { text: 'Runtime and scheduler', link: '/api/runtime' },
          { text: 'Status values', link: '/api/status' }
        ]
      }
    ],
    docFooter: {
      prev: 'Previous',
      next: 'Next'
    },
    socialLinks: [],
    search: {
      provider: 'local'
    },
    footer: {
      copyright: 'DOONOS'
    }
  }
})
