# Changelog

All notable changes to LumaFix are documented in this file.

## [1.0.0] - 2026-12-14

### Added
- Initial production Android release (`1.0.0+1`, application ID `com.lumafix.lumafix`).
- High-performance `lumafix_core` C++17 native image processing engine with multithreaded thread pool, buffer pooling, ARM NEON SIMD acceleration, and deterministic spatial kernels.
- Persistent native preview sessions (`LumaFixSession`) with lock-free cancellation and graceful background worker lifecycle management.
- Native C++ geometry (crop/straighten/rotate/resize), portrait segmentation/effects, selective mask blending, and histogram pipelines bridged via Dart FFI.
- Hardened Android back-navigation and Home-screen exit confirmation behavior.

### Changed
- Modernized Android build toolchain to Gradle `9.5.0`, Android Gradle Plugin `9.3.1`, and Kotlin Gradle Plugin `2.4.20`.
- Configured production Android release signing and multi-ABI native packaging (`arm64-v8a`, `armeabi-v7a`, `x86_64`).
