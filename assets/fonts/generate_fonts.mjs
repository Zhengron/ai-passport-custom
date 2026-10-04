// assets/fonts/generate_fonts.mjs
// 极速躲避游戏的中文子集字体生成脚本(可复现)。
// 用法: node generate_fonts.mjs <noto-sans-sc.ttf>
// 依赖: npm i -g lv_font_conv@1.5.3
// 字体: Noto Sans SC(Google Fonts,OFL 许可)https://github.com/google/fonts/tree/main/ofl/notosanssc
import { spawnSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const fontPath = process.argv[2];
if (!fontPath) {
    console.error('usage: node generate_fonts.mjs <noto-sans-sc.ttf>');
    process.exit(1);
}

// 16px:游戏内全部中文文案的字符清单(与 main/race_ui.c 中的 \u 转义保持一致)。
const CHARS_16 =
    '\u6309\u672C\u83DC\u957F\u8F66\u5355\u5B9A\u52A8\u8FD4\u7EAA' + // 按本菜长车单定动返纪
    '\u4F73\u5F00\u8DDD\u5C40\u6765\u79BB\u5F55\u7C73\u8DD1\u786E' + // 佳开距局来离录米跑确
    '\u4E0A\u59CB\u4E0B\u578B\u9009\u65B0\u91CE\u79FB\u4E00\u518D' + // 上始下型选新野移一再
    '\u62E9\u6700\u4E3B\u505C\u7EE7\u7EED\u56DE\u8D8A' +             // 择最主停继续回越
    '\u96BE\u5EA6\u6162\u4E2D\u5FEB\u8C03\u6574\u5207\u6362';       // 难度慢中快调整切换

// 28px:大标题与大号里程数字所需字符。
const CHARS_28 =
    '\u6781\u901F\u8EB2\u907F\u6E38\u620F\u7ED3\u675F\u7C73';       // 极速躲避游戏结束米

function run(size, symbols, name) {
    const args = [
        '--font', fontPath,
        '--size', String(size),
        '--bpp', '4',
        '--format', 'lvgl',
        '--no-compress',
        '--range', '0x20-0x7E', // 可打印 ASCII(数字、空格、标点、%)
        '--symbols', symbols,
        '--lv-include', 'lvgl.h',
        '--lv-font-name', name,
        '--output', path.join(__dirname, `${name}.c`),
    ];
    const result = spawnSync('lv_font_conv', args, { encoding: 'utf8', shell: true });
    if (result.stdout) process.stdout.write(result.stdout);
    if (result.stderr) process.stderr.write(result.stderr);
    if (result.status !== 0) {
        console.error(`lv_font_conv failed for ${name}`);
        process.exit(result.status ?? 1);
    }
    console.log(`generated ${name}.c`);
}

run(16, CHARS_16, 'app_font_16');
run(28, CHARS_28, 'app_font_28');
