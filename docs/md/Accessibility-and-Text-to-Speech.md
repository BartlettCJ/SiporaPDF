# Accessibility and Text-to-Speech

SiporaPDF Release builds disable document accessibility through Windows UI Automation. Debug builds retain the experimental support inherited from SumatraPDF. The instructions below apply to that experimental support.

## Usage

### Microsoft Narrator

- Start Microsoft Narrator
- Start SiporaPDF
- Open a document in SiporaPDF
- Select text. Microsoft Narrator will now read out the selected text.

If Narrator does not read the selection, switch to another window and return to SiporaPDF.

## Supported configurations

### Supported file types

PDF, XPS, DjVu

### Supported Clients

- Microsoft Narrator

### Unsupported Clients

- NVDA

# Technical Documentation

These are the UI Automation elements exposed by the viewer.

## UIAutomation element structure when a document is loaded

```
Window
 |-> FragmentRoot
     Name: "Canvas"
     ControlType: UIA_CustomControlTypeId
      |
      |-> Fragment
          Name: [filename]
          ControlType: UIA_DocumentControlTypeId 
          NativeWindowHandle: 0
          Patterns: ITextProvider
            |
            | -> Fragment
            |    Name: "Page 1"
            |    Patterns: IValueProvider
            -
            -
            |
            | -> Fragment
                 Name: "Page n"
                 Patterns: IValueProvider
```

## UIAutomation element structure when no document is loaded

```
Window
 |-> FragmentRoot
     Name: "Canvas"
     ControlType: UIA_CustomControlTypeId
      |
      |-> Fragment
          Name: "Start Page"
```
