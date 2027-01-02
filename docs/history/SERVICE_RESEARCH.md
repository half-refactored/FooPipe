# Service Research

## Overview

The NewPipe ecosystem supports a wide range of media services, each with different extraction requirements and operational risks. The most relevant services to UPipe are:

- YouTube
- YouTube Music
- SoundCloud
- PeerTube
- Bandcamp
- media.ccc.de
- other community-supported services in the extractor ecosystem

## Priority services and complexity

### YouTube

- highest complexity
- requires handling player responses, adaptive streams, signatures, and metadata extraction
- likely the most maintenance-intensive service
- should be implemented after the architecture and testing framework are stable

### SoundCloud

- moderate complexity
- API and stream endpoints are more regular than YouTube
- good candidate for the first complete service implementation once the base architecture is in place

### PeerTube

- moderate complexity
- usually API-based and federation-aware
- service variation depends on the instance configuration and media hosting

### Bandcamp

- moderate complexity
- metadata and audio logic are often simpler than YouTube but still require parsing and stream resolution

### media.ccc.de

- moderate complexity
- often uses public video and metadata endpoints with less dynamic client logic than YouTube

## Implementation roadmap

1. Establish service abstraction and fixture-based testing.
2. Implement SoundCloud as the first testable service.
3. Add PeerTube and Bandcamp.
4. Add media.ccc.de and additional community-supported services.
5. Add YouTube last, with a dedicated deciphering and regression testing layer.

## Key decision

Do not assume all services share the same capabilities. Each service implementation should provide explicit supported operations and return structured errors for unsupported actions.
