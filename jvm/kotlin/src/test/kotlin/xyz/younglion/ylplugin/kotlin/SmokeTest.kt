// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

package xyz.younglion.ylplugin.kotlin
import xyz.younglion.ylplugin.YLPlugin
import java.nio.file.Path
import java.nio.file.Files

fun main(args: Array<String>) {
    val path = Path.of(args[0], "examples", "artifacts", "data.ylplugin")
    openPlugin(path) { plugin ->
        check(plugin.readText("catalog.json").contains("42"))
        check(plugin.targets()[1]["required_permissions"] is Map<*, *>)
        check(readMetadata(path) == plugin.metadata())
        plugin.validate()
    }
    val work = Files.createTempDirectory("ylplugin-kotlin-preview")
    try {
        val readme = work.resolve("README.md")
        Files.writeString(readme, "# Kotlin preview\n")
        val manifest = Files.readString(Path.of(args[0],"examples","data","plugin.ylspec")) + "\n[extensions.\"xyz.younglion.ylplugin.presentation\"]\nversion = \"1.0\"\n[[extensions.\"xyz.younglion.ylplugin.presentation\".assets]]\nid = \"readme\"\nrole = \"readme\"\nresource = \"README.md\"\nmedia_type = \"text/markdown\"\nformat = \"markdown\"\nencoding = \"utf-8\"\noffset = 0\nlength = 0\nsha256 = \"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\"\n"
        val preview = work.resolve("presented")
        YLPlugin.create(preview.toString(),manifest,listOf(
            mapOf("path" to "catalog.json","file" to Path.of(args[0],"examples","data","catalog.json").toString(),"media" to "application/json"),
            mapOf("path" to "README.md","file" to readme.toString(),"media" to "text/markdown")
        ))
        check(presentation(preview)["integrity_status"] == "UNVERIFIED")
        check(readPresentationAsset(preview,"readme").contentEquals(Files.readAllBytes(readme)))
        openPresentation(preview) { handle ->
            check(handle.catalog()["integrity_status"] == "UNVERIFIED")
            check(handle.read("readme").contentEquals(Files.readAllBytes(readme)))
        }
    } finally {
        Files.walk(work).use { paths -> paths.sorted(Comparator.reverseOrder()).forEach { Files.delete(it) } }
    }
    check(encryptionSuites().size == 16)
    check(encryptionSuites()[14]["name"] == "ascon-aead128")
    check(YLPlugin.version() == YLPlugin.VERSION)
    println("Kotlin/JNI resource and use lifecycle checks passed")
}
