"""PlatformIO: ghi so ban (bien moi truong CROSSPOINT_BAN) vao CROSSPOINT_VERSION.

Chi cac tep co nhac CROSSPOINT_VERSION phai dich lai khi doi so ban.
"""
import configparser
import os

Import("env")  # noqa: F821

ini = configparser.ConfigParser()
ini.read(os.path.join(env["PROJECT_DIR"], "platformio.ini"), encoding="utf-8")  # noqa: F821
version = "%s-vi.%s" % (ini.get("crosspoint", "version"), os.environ.get("CROSSPOINT_BAN", "nhap"))
if env["PIOENV"].startswith("kg_"):  # noqa: F821  Kinh giay mang so rieng, nguon duy nhat la phien_ban.txt
    ban = os.environ.get("CROSSPOINT_BAN", "nhap")
    with open(os.path.join(env["PROJECT_DIR"], "..", "pack", "phien_ban.txt"), encoding="utf-8") as f:  # noqa: F821
        version = f.read().strip() + ("" if ban.isdigit() else "-" + ban)


# CROSSPOINT_THU_SAP=1 dung mot ban co tinh sap ngay luc khoi dong, chi de thu viec tu quay ve.
THU_SAP = os.environ.get("CROSSPOINT_THU_SAP") == "1"


def them_so_ban(build_env, node):
    noi_dung = node.srcnode().get_contents()
    them = []
    if b"CROSSPOINT_VERSION" in noi_dung:
        them.append(("CROSSPOINT_VERSION", '\\"%s\\"' % version))
    if THU_SAP and b"CROSSPOINT_TEST_CRASH" in noi_dung:
        them.append(("CROSSPOINT_TEST_CRASH", 1))
    if not them:
        return node
    rieng = build_env.Clone()
    rieng.Append(CPPDEFINES=them)
    return rieng.Object(node)[0]


# Khong de duong dan may dung (co ten nguoi dung) lot vao tep firmware qua __FILE__.
CHO_PIO = env.subst("$PROJECT_CORE_DIR").replace("\\", "/")  # noqa: F821
if env["PIOENV"].startswith("kg_may"):  # noqa: F821
    env.Append(CCFLAGS=["-ffile-prefix-map=%s=pio" % CHO_PIO])  # noqa: F821

env.AddBuildMiddleware(them_so_ban)  # noqa: F821
print("So ban firmware: " + version)
