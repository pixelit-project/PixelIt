const fs = require('fs');
const path = require('path');
const { createHash } = require('crypto');

class WebUiBuildIdPlugin {
  apply(compiler) {
    compiler.hooks.emit.tap({ name: 'WebUiBuildIdPlugin', stage: 100 }, compilation => {
      const html = compilation.assets['index.html'].source().toString();
      const id = createHash('sha256').update(html).digest('hex');
      const taggedHtml = html.replace('<head>', `<head><meta name="pixelit-webui-build" content="${id}">`);
      compilation.assets['index.html'] = {
        source: () => taggedHtml,
        size: () => Buffer.byteLength(taggedHtml)
      };
    });
  }
}

module.exports = {
  configureWebpack: {
    plugins: process.env.NODE_ENV === 'production' ? [new WebUiBuildIdPlugin()] : []
  },
  chainWebpack: config => {
    config.plugin('html').tap(args => {
      args[0].previewVisibilitySource = fs.readFileSync(path.join(__dirname, 'public/preview-visibility.js'), 'utf8');
      return args;
    });
  },
  transpileDependencies: [
    'vuetify'
  ],
  publicPath: process.env.NODE_ENV === 'production' ? 'https://pixelit-project.github.io/PixelIt/webui/' : '/'
}
