# Set as default PDF viewer

Windows does not let an app make itself your default viewer: you choose it in Windows.

If SiporaPDF is installed for all users, which is the installer's default, open **Settings > Apps > Default apps**, type `.pdf` in the box under **Set a default for a file type or link type**, select the app shown under it, choose **SiporaPDF** and select **Set default**. Repeat for any other [supported file type](Supported-document-formats.md) you want to associate.

Windows does not list an installation for one user only, or a portable copy, on that page. For those, right-click a PDF in File Explorer and choose **Open with > Choose another app**. At the bottom of the list, select **Choose an app on your PC** and browse to `SiporaPDF.exe`: for an installation for one user it is in `%LOCALAPPDATA%\Programs\SiporaPDF`. Choose **Always** (or the equivalent on your Windows version) to save the association. Keep a portable copy in place so the association continues to work.
