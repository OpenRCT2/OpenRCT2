/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

// The headset's scene: a RemoteImmersiveSpace is a SwiftUI scene, so it is added to SDL's AppKit app through an
// NSHostingSceneRepresentation. Its layer and the headset go to VisionPro.macOS.mm, which draws.

import AppKit
import ARKit
import CompositorServices
import SwiftUI

@available(macOS 26.0, *)
private struct LayerConfiguration: CompositorLayerConfiguration {
    func makeConfiguration(capabilities: LayerRenderer.Capabilities, configuration: inout LayerRenderer.Configuration) {
        let layouts = capabilities.supportedLayouts(options: [])
        configuration.layout = layouts.contains(.layered) ? .layered : layouts.contains(.dedicated) ? .dedicated : .shared
        configuration.isFoveationEnabled = capabilities.supportsFoveation
        configuration.depthFormat = .depth32Float
        if capabilities.supportedColorFormats(options: []).contains(.bgra8Unorm_srgb) {
            configuration.colorFormat = .bgra8Unorm_srgb
        }
    }
}

@available(macOS 26.0, *)
private struct ParkContent: CompositorContent {
    @Environment(\.remoteDeviceIdentifier) private var device

    var body: some CompositorContent {
        CompositorLayer(configuration: LayerConfiguration()) { layer in
            guard let device else {
                openrct2_visionpro_log(true, "The space opened without a headset to track")
                return
            }
            openrct2_visionpro_render(layer, device.cDevice)
        }
    }
}

@available(macOS 26.0, *)
@MainActor
private final class VisionProScene: NSObject, NSMenuItemValidation {
    static let shared = VisionProScene()
    private static let spaceID = "park"

    // Reads the scene's current environment through its representation (whose type is opaque), once it is added
    private var readEnvironment: (() -> EnvironmentValues)?

    private func environment() -> EnvironmentValues {
        if let readEnvironment { return readEnvironment() }
        let representation = NSHostingSceneRepresentation {
            RemoteImmersiveSpace(id: Self.spaceID) {
                ParkContent()
            }
            // A remote space cannot be mixed (macOS 26 offers full and progressive only): progressive keeps the
            // room around the space, and the Digital Crown turns it up to full
            .immersionStyle(selection: .constant(.progressive), in: .progressive, .full)
        }
        NSApplication.shared.addSceneRepresentation(representation)
        openrct2_visionpro_scene_added()
        readEnvironment = { representation.environment }
        return representation.environment
    }

    // Before the app quits: the headset only gives the Mac's display back when its space closes
    func closeSpace() {
        guard let readEnvironment else {
            openrct2_visionpro_space_closed()
            return
        }
        let scene = readEnvironment()
        Task {
            await scene.dismissImmersiveSpace()
            openrct2_visionpro_space_closed()
        }
    }

    func installMenuItem() {
        let item = NSMenuItem(title: "Show on Apple Vision Pro", action: #selector(toggle(_:)), keyEquivalent: "")
        item.target = self
        guard let menu = NSApp.windowsMenu ?? NSApp.mainMenu?.item(withTitle: "Window")?.submenu else {
            openrct2_visionpro_log(true, "No Window menu to add Show on Apple Vision Pro to")
            return
        }
        menu.addItem(.separator())
        menu.addItem(item)
    }

    @objc func toggle(_ sender: NSMenuItem) {
        let scene = environment()
        if openrct2_visionpro_is_drawing() {
            Task { await scene.dismissImmersiveSpace() }
            return
        }
        Task {
            switch await scene.openImmersiveSpace(id: Self.spaceID) {
            case .opened: openrct2_visionpro_log(false, "Space opened on the headset")
            case .userCancelled: openrct2_visionpro_log(false, "The connection was declined")
            case .error: openrct2_visionpro_log(true, "The space could not be opened")
            @unknown default: openrct2_visionpro_log(true, "The space did not open")
            }
        }
    }

    func validateMenuItem(_ item: NSMenuItem) -> Bool {
        item.state = openrct2_visionpro_is_drawing() ? .on : .off
        return environment().supportsRemoteScenes
    }
}

@_cdecl("openrct2_visionpro_install_menu")
public func openrct2_visionpro_install_menu() {
    guard #available(macOS 26.0, *) else { return }
    MainActor.assumeIsolated {
        VisionProScene.shared.installMenuItem()
    }
}

@_cdecl("openrct2_visionpro_close_space")
public func openrct2_visionpro_close_space() {
    guard #available(macOS 26.0, *) else {
        openrct2_visionpro_space_closed()
        return
    }
    MainActor.assumeIsolated {
        VisionProScene.shared.closeSpace()
    }
}
