# PyInstaller: pyinstaller EasyVNA-Desktop.spec  -> dist/EasyVNA-Desktop(.exe/.app)
import sys
a = Analysis(["run.py"], datas=[("easyvna_desktop/icon.png", "easyvna_desktop"),
                                ("easyvna_desktop/demo", "easyvna_desktop/demo")],
             excludes=["tkinter", "matplotlib", "PyQt5", "PyQt6", "PySide2", "IPython", "scipy", "PIL",
                       "pkg_resources", "setuptools", "pyqtgraph.opengl", "OpenGL",
                       "PySide6.QtQuick", "PySide6.QtQml", "PySide6.QtPdf", "PySide6.QtNetwork",
                       "PySide6.QtWebEngineCore", "PySide6.QtMultimedia", "PySide6.Qt3DCore",
                       "PySide6.QtTest"])
# Qt libraries the app does not use
_drop = ("Qt6Quick", "Qt6Qml", "Qt6Pdf", "Qt6VirtualKeyboard", "Qt6WebEngine", "Qt63D", "Qt6Multimedia")
a.binaries = [b for b in a.binaries if not any(d in b[0] for d in _drop)]
pyz = PYZ(a.pure)
icon = "icon.ico" if sys.platform == "win32" else ("icon.icns" if sys.platform == "darwin" else None)
exe = EXE(pyz, a.scripts, a.binaries, a.datas, name="EasyVNA-Desktop", console=False, icon=icon,
          upx=False)
if sys.platform == "darwin":
    app = BUNDLE(exe, name="EasyVNA-Desktop.app", icon=icon, bundle_identifier="at.oe4jhw.easyvna-desktop",
                 info_plist={"NSHighResolutionCapable": True})
