import struct
from io import BytesIO
from pathlib import Path
from PIL import Image, ImageFilter


def make_dib_entry(img_rgba: Image.Image) -> bytes:
    """
    Tao du lieu DIB (Device Independent Bitmap) 32-bit RGBA chuan Microsoft Windows Icon
    cho cac sub-images kich thuoc nho (<= 128x128).
    Bao gom BITMAPINFOHEADER (40 bytes), XOR mask (BGRA bottom-up), va AND mask (1-bit).
    """
    w, h = img_rgba.size
    bi_size = 40
    bi_width = w
    bi_height = h * 2  # Chuan Windows ICO DIB: chieu cao gap doi (XOR + AND mask)
    bi_planes = 1
    bi_bit_count = 32
    bi_compression = 0  # BI_RGB
    bi_size_image = w * h * 4

    header = struct.pack(
        "<IIIHHIIIIII",
        bi_size,
        bi_width,
        bi_height,
        bi_planes,
        bi_bit_count,
        bi_compression,
        bi_size_image,
        0,  # biXPelsPerMeter
        0,  # biYPelsPerMeter
        0,  # biClrUsed
        0,  # biClrImportant
    )

    # Pixel data: BGRA luu theo thu tu bottom-up (tu duoi len tren)
    raw = img_rgba.tobytes("raw", "BGRA")
    row_bytes = w * 4
    pixels = bytearray(w * h * 4)
    for y in range(h):
        src_row = raw[(h - 1 - y) * row_bytes : (h - y) * row_bytes]
        pixels[y * row_bytes : (y + 1) * row_bytes] = src_row

    # AND mask (1 bit/pixel, padding moi hang len boi so 32-bit = 4 bytes)
    row_stride = ((w + 31) // 32) * 4
    and_mask = bytearray(row_stride * h)
    alpha = img_rgba.getchannel("A").tobytes()
    for y in range(h):
        for x in range(w):
            if alpha[(h - 1 - y) * w + x] == 0:
                and_mask[y * row_stride + (x // 8)] |= 1 << (7 - (x % 8))

    return header + pixels + and_mask


def generate_app_icon():
    """
    Tao bo Icon app_icon.ico va app_icon.png sieu sac net tu anh goc HDplus_zamboni.webp:
    1. Giu nguyen 100% mau sac, ty le va kenh alpha trong suot.
    2. Su dung thuat toan thu nho cao cap LANCZOS truc tiep tu anh goc cho tung kich thuoc.
    3. Ap dung UnsharpMask tinh te o cac kich thuoc nho de tranh mat chi tiet tren Windows Explorer.
    4. Xay dung file .ico chuan Microsoft voi thu tu giam dan (256x256 o dau tien),
       ket hop PNG 256x256 va native DIB 32-bit cho cac kich thuoc con lai (128, 64, 48, 32, 24, 16).
    """
    assets_dir = Path(__file__).resolve().parent
    project_root = assets_dir.parent.parent

    # Tim file anh goc HDplus_zamboni.webp
    src_candidates = [
        project_root / "image" / "HDplus_zamboni.webp",
        assets_dir / "HDplus_zamboni.webp",
    ]
    src_path = None
    for cand in src_candidates:
        if cand.is_file():
            src_path = cand
            break

    if not src_path:
        raise FileNotFoundError("Khong tim thay file anh goc HDplus_zamboni.webp!")

    print(f"Loading high-resolution original image: {src_path}")
    src_img = Image.open(src_path).convert("RGBA")
    w, h = src_img.size
    print(f"Original size: {w}x{h}, Mode: {src_img.mode}")

    # Tao canvas vuong hoan hao de giu dung ty le goc va khong bi meo
    max_side = max(w, h)
    sq_img = Image.new("RGBA", (max_side, max_side), (0, 0, 0, 0))
    offset_x = (max_side - w) // 2
    offset_y = (max_side - h) // 2
    sq_img.paste(src_img, (offset_x, offset_y), src_img)

    # Luu file PNG chat luong cao 512x512 cho UI va Tkinter iconphoto
    png_512 = sq_img.resize((512, 512), Image.Resampling.LANCZOS)
    png_path = assets_dir / "app_icon.png"
    png_512.save(png_path, format="PNG", optimize=True)
    print(f"Saved high-res PNG at: {png_path}")

    # Cac kich thuoc chuan cho Windows Display Scaling (100%, 125%, 150%, 200%)
    # Sap xep theo thu tu tu LON DEN NHO (chuan Microsoft ICO: 256x256 nam o dau tien)
    target_sizes = [256, 128, 64, 48, 32, 24, 16]
    entries_data = []

    for sz in target_sizes:
        # Thu nho truc tiep tu canvas anh goc bang LANCZOS
        resized = sq_img.resize((sz, sz), Image.Resampling.LANCZOS)

        # O cac kich thuoc nho, tang do sac net cua canh de tranh mo nhoe tren Explorer
        if sz == 64:
            resized = resized.filter(ImageFilter.UnsharpMask(radius=1.0, percent=120, threshold=2))
        elif sz == 48:
            resized = resized.filter(ImageFilter.UnsharpMask(radius=1.0, percent=140, threshold=2))
        elif sz == 32:
            resized = resized.filter(ImageFilter.UnsharpMask(radius=0.9, percent=160, threshold=2))
        elif sz == 24:
            resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=180, threshold=2))
        elif sz == 16:
            resized = resized.filter(ImageFilter.UnsharpMask(radius=0.7, percent=200, threshold=2))

        # Dinh dang du lieu cho tung kich thuoc:
        # 256x256: PNG stream chuan (Vista+ / Win10 / Win11)
        # <= 128x128: Native DIB 32-bit (User32 / GDI doc truc tiep, khong bi mo boi bilinear fallback)
        if sz == 256:
            bio = BytesIO()
            resized.save(bio, format="PNG", optimize=True)
            img_bytes = bio.getvalue()
        else:
            img_bytes = make_dib_entry(resized)

        entries_data.append((sz, sz, img_bytes))

    # Ghi file ICO chuan Microsoft
    ico_io = BytesIO()
    # ICONDIR: 2 bytes reserved (0), 2 bytes type (1 = icon), 2 bytes count (7)
    ico_io.write(struct.pack("<HHH", 0, 1, len(entries_data)))

    # Tinh toan offset bat dau cua image data
    offset = 6 + len(entries_data) * 16

    for w_s, h_s, b in entries_data:
        b_w = 0 if w_s == 256 else w_s
        b_h = 0 if h_s == 256 else h_s
        # ICONDIRENTRY: w(1), h(1), colors(1), res(1), planes(2=1), bpp(2=32), size(4), offset(4)
        ico_io.write(struct.pack("<BBBBHHII", b_w, b_h, 0, 0, 1, 32, len(b), offset))
        offset += len(b)

    for _, _, b in entries_data:
        ico_io.write(b)

    ico_path = assets_dir / "app_icon.ico"
    ico_path.write_bytes(ico_io.getvalue())
    print(f"Saved multi-resolution Windows ICO at: {ico_path} ({len(ico_io.getvalue())} bytes)")


if __name__ == "__main__":
    generate_app_icon()
