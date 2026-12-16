# MAGDA's automations, switched off

These are MAGDA's own GitHub Actions workflows. GitHub only runs workflows in
`.github/workflows/`, so keeping them here switches them off without deleting
them. Several expect MAGDA's self-hosted machines, signing certificates and
cloud caches, which we don't have, and the rest would spend our free build
minutes. Our own workflows live in `.github/workflows/`.

`dependabot.yml` (automatic dependency-update pull requests) and `CODEOWNERS`
(automatic review requests to MAGDA's maintainers) are switched off the same way.
