# Contributing

Thanks for helping. This page says how to report a problem, ask for a new HmiMain build and send a change.

## Before you start

- Read the [FAQ](FAQ.md) and [Troubleshooting](cpl/README.md#troubleshooting).
- Search the open issues and pull requests, and try the latest release: many reports are already fixed there.

## Reporting a problem

Open an issue with the **Problem report** form and attach the logs it asks for. Without logs a problem can rarely be
found. Never attach `fs0.img` (it holds the VIN and other private data) or your `MFI/` files.

## Asking for a new HmiMain build

Follow [Supported HmiMain builds](cpl/README.md#supported-hmimain-builds) and open an issue with the **Unsupported
HmiMain build or DSP image** form. If you can add the build yourself, a pull request is welcome too.

## Sending a change

- **Send fixes as a pull request.** Before a larger feature, ask in an issue first: the maintainer may already have
  the same change, released or on its way.
- **Open the pull request against `main`.** The maintainer moves it to `milestone`.
- **Leave out unrelated commits and files.**
- **Leave `aa/` as it is.** It stays unchanged until this repository is merged back into
  [josemalm32/bmw-cic-androidauto](https://github.com/josemalm32/bmw-cic-androidauto). Send Android Auto changes
  there.
- **Say why a new setting is needed.** Settings that people rarely change belong in the install menu or in `CPLSET/`
  on the stick rather than in the plugin on the CIC.
- **Keep the flash small.** `CPPlugin.so` lives in the CIC's NOR flash, which has little room. Put code and texts in
  `libcicplay.so` on the HDD where you can.
- **Use the CIC's own UI components**, listed in
  [cic-plugin-framework](https://github.com/josemalm32/cic-plugin-framework/blob/main/docs/cic-components.md).

### Title and description

Pull requests are squash merged. Most titles follow `<area>: <what changes>` in a plain sentence, for example
`cpl: get the sound back when the CIC is woken right after going to sleep`.

In the description, say:

- what changes and why, with a link to the issue if there is one;
- what you tested and where: the car, the HmiMain build, the phone and OS version, wired or wireless (which
  adapter), and the release or commit it is based on. If it was not tested in a car, say so.

## Building

[cpl/README.md](cpl/README.md#getting-the-sources) says how to get the sources (with their submodules) and build the
stick. Releases, named by date (for example 2026.12.16), are made by the maintainer.
