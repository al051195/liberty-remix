import Foundation

enum FusionFixArchive {
  static let version = "5.1.2"
  private static let size = 213_539_085
  private static let sha256 = "138f4067a2d2f09df2df80c4378407ad7c742be0e3b99f090633d50820bb2450"

  static func extract(_ archive: URL, in staging: URL) async throws -> URL {
    guard FileDigest.hasSize(archive, size) else { throw invalidArchive }
    guard let extractor = GameInput.extractor else { throw Failure(GameInput.missingExtractorMessage) }
    let fm = FileManager.default
    // Check and extract the same private copy, even if the original is replaced.
    let local = staging.appendingPathComponent("fusionfix.zip")
    try fm.copyItem(at: archive, to: local)
    guard try FileDigest.sha256(local, size: size) == sha256 else { throw invalidArchive }
    let output = staging.appendingPathComponent("fusionfix", isDirectory: true)
    try fm.createDirectory(at: output, withIntermediateDirectories: false)
    let result = await Run.run(extractor, ["x", "-y", "-o" + output.path, local.path, "update/*"])
    try Task.checkCancellation()
    guard result.ok, fm.fileExists(atPath: output.appendingPathComponent("update/common/text/americanFF.gxt").path) else {
      throw Failure("Could not extract FusionFix’s update folder. " + result.output.suffix(500))
    }
    return output
  }

  private static var invalidArchive: Failure {
    Failure("Choose the unmodified FusionFix \(version) release ZIP. Its size or SHA-256 did not match.")
  }
}
