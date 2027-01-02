# Research Notes

## NewPipe ecosystem

NewPipe organizes its architecture around a few core principles:

- extraction logic is separated from the UI
- services are modular, with each service implementing a common abstraction
- HTTP requests, parsing, and stream resolution are centralized
- services are responsible for endpoint-specific logic, not the application shell

This is the main design model for UPipe: keep the UI and platform behavior independent from the extraction pipeline and create a reusable service interface.

## Key architectural lessons

1. A common service abstraction is more reliable than ad-hoc code for each site.
2. Service-specific logic should be isolated behind an interface and a data model layer.
3. Extraction code should be tested with saved fixtures rather than live network calls.
4. Network failures, redirects, rate limits, and beta API changes should be handled as structured errors.
5. UI code should not directly own fetching or parsing logic.

## Qt and QML guidance

Because the codebase must support both desktop Linux and Ubuntu Touch, UPipe should use:

- Qt Core and Network for application logic
- Qt QML for the UI shell
- Qt Quick Controls where available
- a minimal platform abstraction layer for desktop vs Ubuntu Touch differences

## Ubuntu Touch guidance

For Ubuntu Touch packaging, the project must plan for:

- app confinement and permission boundaries
- content access rules
- background audio constraints
- storage placement consistent with the app sandbox
- media and notification integration via platform APIs

## Scope decisions for UPipe

The initial phase should not implement full YouTube extraction or all streaming services. Instead, the project should establish the architecture, build pipeline, common service abstractions, and a desktop app shell. Once the base is verified, the service implementations can be added in phases.
