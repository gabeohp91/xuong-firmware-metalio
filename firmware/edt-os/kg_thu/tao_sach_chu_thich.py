"""Tạo sach/chu_thich.epub để thử chú thích, căn đều và gạch câu đang nghe. Chữ tự viết. Dùng: tao_sach_chu_thich.py"""
import zipfile
from pathlib import Path
RA = Path(__file__).resolve().parent / "sach/chu_thich.epub"; RA.parent.mkdir(exist_ok=True)
X = '<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><head><title>t</title></head><body>%s</body></html>'
DAI = "Con nước lên chậm trong đêm, đẩy lớp bèo vào sát chân cầu ván. Người lái đò già ngồi vá lưới dưới mái lá, thỉnh thoảng lại ngẩng lên nghe tiếng máy nổ từ phía cửa sông. Ông bảo mùa này cá linh về sớm hơn mọi năm, mà chợ thì vẫn họp đúng con trăng. "
c1 = ("<h1>Bến sông</h1>"
      '<p>Chợ nổi họp từ bốn giờ sáng<a epub:type="noteref" href="notes.xhtml#n1">1</a>, khi sương còn dày trên mặt nước và ghe chở trái cây đã neo kín hai bờ.</p>'
      '<p>Người ta treo hàng lên cây bẹo<sup><a href="notes.xhtml#n2">2</a></sup> để khách nhìn từ xa mà biết ghe bán thứ gì. Mặt chợ rộng chừng 900 m<sup>2</sup>, xem thêm ở <a href="c2.xhtml#dau">trang 12</a>.</p>'
      '<p>Mùa nước nổi kéo dài ba tháng<a href="#tai_cho">[*]</a>, đường bộ ngập nên mọi thứ đều đi bằng xuồng.</p>'
      '<p id="tai_cho">[*] Thường từ tháng tám đến tháng mười một.</p>'
      '<p>Liên kết hỏng<sup><a href="notes.xhtml#khong_co">9</a></sup> thì máy báo, không treo.</p>') + f"<p>{DAI * 9}</p>" + f"<p>{DAI}</p>" * 4
c2 = '<h1 id="dau">Con trăng</h1>' + f"<p>{DAI}</p>" * 8
nt = ("<h2>Chú thích</h2>"
      '<aside id="n1" epub:type="footnote"><p>Chợ nổi là chợ họp trên sông, người mua và người bán đều đi bằng ghe xuồng. <a href="c1.xhtml#r1">↩</a></p><p>Đoạn thứ hai của chú thích một.</p></aside>'
      f'<aside id="n2" epub:type="footnote"><p>Cây bẹo là cây sào dựng ở mũi ghe để treo món hàng đang bán. {DAI * 6}</p></aside>')
MF = [("c1", "c1.xhtml", c1), ("c2", "c2.xhtml", c2), ("nt", "notes.xhtml", nt)]
with zipfile.ZipFile(RA, "w", zipfile.ZIP_DEFLATED) as z:
    def ghi(t, d): z.writestr(zipfile.ZipInfo(t, (2026, 1, 1, 0, 0, 0)), d)
    ghi("mimetype", "application/epub+zip")
    ghi("META-INF/container.xml", '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/c.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
    ghi("OEBPS/c.opf", '<?xml version="1.0" encoding="utf-8"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="i"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="i">thu-chu-thich</dc:identifier><dc:title>Bến sông có chú thích</dc:title><dc:language>vi</dc:language></metadata><manifest>'
        + "".join(f'<item id="{i}" href="{t}" media-type="application/xhtml+xml"/>' for i, t, _ in MF) + "</manifest><spine>" + "".join(f'<itemref idref="{i}"/>' for i, _, _ in MF) + "</spine></package>")
    for _, t, d in MF: ghi("OEBPS/" + t, X % d)
