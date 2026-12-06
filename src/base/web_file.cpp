// Web build only: reading a disc image by URL with byte-range requests: a local file the player
// picked (blob: URL) or one served over HTTP by web/serve.py.
// The ISO is far bigger than WebAssembly memory, so it is read on demand in 1 MiB blocks.
// Requests are synchronous XHR: File::read_at is a blocking API, and the server is local.
#if defined(__EMSCRIPTEN__)
#include "base/file.h"

#include <emscripten.h>

#include <algorithm>
#include <cstring>

// clang-format off
EM_JS(double, gt3r_web_head, (const char* url), {
    try {
        const path = UTF8ToString(url);
        const x = new XMLHttpRequest();
        if (path.startsWith('blob:')) {
            // A local file the player picked: blob URLs only support GET, and a one-byte range
            // reports the full size in Content-Range.
            x.open('GET', path, false);
            x.setRequestHeader('Range', 'bytes=0-0');
            x.overrideMimeType('text/plain; charset=x-user-defined');
            x.send();
            if (x.status !== 206 || x.responseText.length !== 1) return -1;
            const m = /^bytes 0-0[/]([0-9]+)$/.exec(x.getResponseHeader('Content-Range') || '');
            const size = m ? Number(m[1]) : -1;
            return Number.isSafeInteger(size) && size > 0 ? size : -1;
        }
        // A disc served over HTTP (web/serve.py).
        x.open('HEAD', path, false);
        x.send();
        if (x.status !== 200) return -1;
        return Number(x.getResponseHeader('Content-Length'));
    } catch (e) { return -1; }
});

// Reads [off, off+len) into out; returns the byte count read, or -1.
EM_JS(int, gt3r_web_range, (const char* url, double off, int len, unsigned char* out), {
    try {
        const x = new XMLHttpRequest();
        x.open('GET', UTF8ToString(url), false);
        x.setRequestHeader('Range', 'bytes=' + off + '-' + (off + len - 1));
        // Binary over a synchronous request: bytes come back as chars 0..255 (responseType
        // can't be set on the main thread).
        x.overrideMimeType('text/plain; charset=x-user-defined');
        x.send();
        // 206: the range asked for. 200: a server that ignored the range sent the whole file,
        // which is only the right bytes when reading from the start.
        if (x.status !== 206 && !(x.status === 200 && off === 0)) return -1;
        const s = x.responseText;
        if (s.length < len) return -1;
        const n = len;
        for (let i = 0; i < n; i++) HEAPU8[out + i] = s.charCodeAt(i) & 0xff;
        return n;
    } catch (e) { return -1; }
});
// clang-format on

namespace gt3r {

constexpr u64 kBlock = 1 << 20;

double web_file_size(const std::string& url) { return gt3r_web_head(url.c_str()); }

// 64 MiB of recently read blocks: the music, movie and game data stream from different parts of
// the disc at once, and every miss is a blocking request.
constexpr size_t kBlocks = 64;

void File::web_read(u64 offset, u8* out, size_t len) {
    while (len > 0) {
        const u64 index = offset / kBlock;
        WebBlock* blk = nullptr;
        for (WebBlock& b : web_blocks_)
            if (b.index == index) { blk = &b; break; }
        if (!blk) {
            if (web_blocks_.size() < kBlocks) blk = &web_blocks_.emplace_back();
            else blk = &*std::min_element(web_blocks_.begin(), web_blocks_.end(),
                                          [](const WebBlock& x, const WebBlock& y) { return x.last_use < y.last_use; });
            const u64 start = index * kBlock;
            const int want = static_cast<int>(std::min<u64>(kBlock, size_ - start));
            blk->data.resize(kBlock);
            blk->index = ~u64(0);
            if (gt3r_web_range(path_.c_str(), static_cast<double>(start), want, blk->data.data()) != want)
                throw FormatError("read failed in " + path_);
            blk->index = index;
        }
        blk->last_use = ++web_clock_;
        const u64 in_block = offset - index * kBlock;
        const size_t n = static_cast<size_t>(std::min<u64>(len, kBlock - in_block));
        std::memcpy(out, blk->data.data() + in_block, n);
        out += n;
        offset += n;
        len -= n;
    }
}

} // namespace gt3r
#endif
