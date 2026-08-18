import SwiftUI

struct ContentView: View {
    private let bridge = CadlSampleBridge()
    private let pollTimer = Timer.publish(every: 0.05, on: .main, in: .common).autoconnect()

    @State private var status = "idle"
    @State private var level: Double = 0
    @State private var dumpOn = false
    @State private var loopbackOn = false
    @State private var toneOn = false

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text(status)
                .font(.body)

            ProgressView(value: level)
                .progressViewStyle(.linear)

            Button(loopbackOn ? "Stop loopback" : "Start loopback") {
                if loopbackOn {
                    bridge.stopLoopback()
                } else {
                    _ = bridge.startLoopback(dumpDirectory())
                }
            }
            .buttonStyle(.borderedProminent)

            Button(toneOn ? "Stop 440Hz tone" : "Start 440Hz tone") {
                if toneOn {
                    bridge.stopTone()
                } else {
                    _ = bridge.startTone()
                }
            }
            .buttonStyle(.bordered)

            Button(dumpOn ? "Disable PCM dump" : "Enable PCM dump") {
                dumpOn.toggle()
                bridge.setDumpEnabled(dumpOn)
            }
            .buttonStyle(.bordered)

            Text("Use wired headphones for loopback to avoid feedback. PCM dumps are written to the app Documents directory.")
                .font(.footnote)
                .foregroundColor(.secondary)

            Spacer()
        }
        .padding(24)
        .onReceive(pollTimer) { _ in
            status = bridge.status()
            level = Double(bridge.currentLevel())
            loopbackOn = bridge.isLoopbackActive()
            toneOn = bridge.isToneActive()
        }
    }

    private func dumpDirectory() -> String {
        FileManager.default
            .urls(for: .documentDirectory, in: .userDomainMask)
            .first?
            .path ?? NSTemporaryDirectory()
    }
}
