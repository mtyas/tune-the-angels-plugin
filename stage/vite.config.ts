import { defineConfig } from 'vite';

// Relative paths: the plugin serves this bundle from memory under its own resource root.
export default defineConfig({
  base: './',
  build: {
    outDir: 'dist',
    emptyOutDir: true,
    assetsInlineLimit: 0,
    chunkSizeWarningLimit: 2000,
    rollupOptions: { output: { entryFileNames: 'stage.js', assetFileNames: '[name][extname]', chunkFileNames: '[name].js' } },
  },
});
