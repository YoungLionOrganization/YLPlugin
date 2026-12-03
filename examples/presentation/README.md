# Lazy plugin front page (0.1.4 development)

This host example uses the native Python discovery API, not a second parser.
The initial view lists descriptor roles and sizes without reading their bodies.
A requested document is displayed as escaped plain text; the example never
renders HTML, runs Markdown code, follows links or fetches external resources.
An icon is fetched only when explicitly requested and exported to a new
caller-specified file; full decoding, dimension and pixel budgets belong to the
host. A verified asset hash does not authenticate the publisher.

Build a package from the existing data example, using an explicit project root:

```sh
ylplugin create --manifest examples/data/plugin.ylspec \
  --root examples/data --project-root examples/presentation --output preview.ylplugin
python examples/presentation/frontpage.py preview.ylplugin
python examples/presentation/frontpage.py preview.ylplugin --view readme
```

For a package with a declared icon, request it separately:

```sh
python examples/presentation/frontpage.py preview.ylplugin --view icon --icon-output icon-preview.png
```

Use matching 0.1.4 development CLI and Python/native library versions. A source
build can pass `--library /path/to/libylplugin.so` and use the source Python
binding on PYTHONPATH. The published 0.1.3 SDK does not expose this example's API.
