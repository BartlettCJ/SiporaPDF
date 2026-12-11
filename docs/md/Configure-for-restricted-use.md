# Configure for restricted use

SiporaPDF can be configured for restricted use.

A restricted mode is useful if you want to use SiporaPDF as a bundled viewer for your program's documentation or in kiosk mode.

In restricted mode some actions that are not appropriate in such context are disabled:

- opening new files
- launching URLs from within PDF document
- text and image selection
- printing
- changing default settings
- saving to disk
- a history of recently opened files
- TeX preview support
- registering as a default PDF viewer
- opening with Adobe Acrobat
- e-mailing PDF

Start SiporaPDF with `-restrict` for the built-in restrictive policy. To set individual policies, place `sumatrapdfrestrict.ini` beside the executable. See `docs/sumatrapdfrestrict.ini` in the [source distribution](Source-code-downloads.md) for the setting names and syntax.

Opening the local manual requires disk access and permission to open `file` links. With a custom policy, set `DiskAccess = 1` and include `file` in `LinkProtocols` to allow Help to open. These application policies are independent of the permissions encoded in a PDF.
