import { sveltekit } from '@sveltejs/kit/vite';
import { defineConfig } from 'vite';

export default defineConfig({
  plugins: [sveltekit()],
  // Expose GAPA_PWA (set by CMake) to client code via import.meta.env.GAPA_PWA
  envPrefix: ['VITE_', 'GAPA_'],
  server: {
    proxy: {
      '/api': {
        target: 'http://localhost:8080',
        changeOrigin: true,
      },
    },
  },
});
