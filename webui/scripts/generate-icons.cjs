// Generate PWA icons from favicon SVG using sharp.
// Only runs in PWA mode (GAPA_PWA=ON, set by the GAPA_PWA CMake option).
const sharp = require('sharp');
const fs = require('fs');
const path = require('path');

if (process.env.GAPA_PWA !== 'ON') {
  console.log('Skipping PWA icon generation (GAPA_PWA != ON)');
  process.exit(0);
}

const staticDir = path.resolve(__dirname, '..', 'static-pwa');
const faviconPath = path.resolve(__dirname, '..', 'src/lib/assets/favicon.svg');

async function generateIcon(size) {
  const pad = Math.round(size * 0.16);
  const inner = size - pad * 2;

  // Wrap the favicon SVG in a composition with dark background
  const svg = `<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="${size}" height="${size}" viewBox="0 0 ${size} ${size}">
  <defs>
    <clipPath id="rounded">
      <rect width="${size}" height="${size}" rx="${Math.round(size * 0.2)}" ry="${Math.round(size * 0.2)}"/>
    </clipPath>
  </defs>
  <!-- Background -->
  <rect width="${size}" height="${size}" fill="#0f1419" clip-path="url(#rounded)"/>
  <!-- Foreground favicon scaled and centered -->
  <g transform="translate(${pad}, ${pad}) scale(${inner / 128}, ${inner / 128})">
    <polygon points="3,6 29,6 69,122 43,122" fill="#e60000"/>
    <polygon points="31,6 57,6 97,122 71,122" fill="#00ee33"/>
    <polygon points="59,6 85,6 125,122 99,122" fill="#0066ff"/>
  </g>
</svg>`;

  const outPath = path.join(staticDir, `icon-${size}.png`);
  await sharp(Buffer.from(svg)).png().toFile(outPath);
  console.log(`Generated ${outPath}`);
}

async function main() {
  await generateIcon(192);
  await generateIcon(512);
  await generateIcon(180).then(() => {
    fs.copyFileSync(
      path.join(staticDir, 'icon-180.png'),
      path.join(staticDir, 'apple-touch-icon.png')
    );
    fs.unlinkSync(path.join(staticDir, 'icon-180.png'));
    console.log('Generated apple-touch-icon.png (180x180)');
  });
  await generateIcon(48).then(() => {
    fs.renameSync(
      path.join(staticDir, 'icon-48.png'),
      path.join(staticDir, 'favicon-48.png')
    );
    console.log('Generated favicon-48.png');
  });
  console.log('Icon generation complete.');
}

main().catch((err) => {
  console.error('Icon generation failed:', err);
  process.exit(1);
});
