# Roadmap and presentation assets

The [repository roadmap](../../ROADMAP.md) is the delivery source of truth.
0.1.3 is the release baseline. Development 0.1.4 implements P1–P4 writer,
catalog, selective reads, CLI and language SDKs, plus P5 examples/tests.
Final same-commit core and language CI and publication remain release gates.

See the [catalog usage](../presentation-catalog.md), [design rationale](../design/presentation-assets.md),
[lazy front-page example](../../examples/presentation/README.md) and
[candidate notes](../releases/v0.1.4.md). Future milestones cover chunking,
modular runtimes, authenticated discovery, sandboxing, remote distribution,
delta updates, wider SDKs and stabilization.

Asset bodies remain separate from metadata; hosts request them explicitly.
Hash-verified bytes are not publisher authentication.
