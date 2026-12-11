# Security policy

Thank you for taking the time to look at SiporaPDF's security. Reports are welcome, however small.

## Reporting a problem privately

Please use GitHub's private vulnerability reporting: open the repository's
[Security tab](https://github.com/BartlettCJ/SiporaPDF/security) and choose **Report a vulnerability**, or go
straight to the [new report form](https://github.com/BartlettCJ/SiporaPDF/security/advisories/new). The report is
visible only to you and the maintainer, and it can be discussed and fixed there before anything is made public.

Please do not open a public issue for a security problem.

A helpful report says:

- the SiporaPDF version from **Help > About**, and whether you used the installer or the portable ZIP;
- what happens and what you expected, with the steps to make it happen;
- a document or file that shows the problem, if one is needed. A small file made for the purpose is best; please do
  not send documents that contain anything private.

SiporaPDF is a small project maintained by one person, so a reply may take a few days. Please allow time for a fix
to be released before you publish details.

## Supported versions

Security fixes go into the latest release on the
[Releases page](https://github.com/BartlettCJ/SiporaPDF/releases). If you can, check whether a problem is still
present in the latest release before reporting it.

## What is in scope

- Opening a document, comic book archive or image that makes SiporaPDF crash, read or write memory it should not, or
  run code.
- SiporaPDF reaching the network when you did not ask it to (see [Privacy](docs/md/Privacy.md) for what it does and
  does not do).
- Ways for another program, a document or a command line to make SiporaPDF start other programs or reach files it
  should not, for example through DDE, window messages, inverse search or the restricted-use settings.
- The installer and uninstaller: changing or removing anything other than SiporaPDF's own files and registry
  entries, or files left where others could replace them.
- Problems in the libraries SiporaPDF includes (MuPDF and those listed in
  [sipora/THIRD-PARTY-NOTICES.md](sipora/THIRD-PARTY-NOTICES.md)), when they can be reached through SiporaPDF.

Ordinary bugs, such as a page drawn wrongly or a slow document, are welcome in the
[issue tracker](https://github.com/BartlettCJ/SiporaPDF/issues).

## Problems that are also in SumatraPDF

Most of SiporaPDF's code comes from SumatraPDF. If a problem is also present in SumatraPDF, please report it to the
SumatraPDF project as well, following the security policy in the `SECURITY.md` file of its
[repository](https://github.com/sumatrapdfreader/sumatrapdf), so that its users benefit from the fix too. The same
applies to problems in MuPDF or another library: reporting them to the library's own maintainers helps everyone who
uses it. You are welcome to mention in your SiporaPDF report where else you have sent it.
