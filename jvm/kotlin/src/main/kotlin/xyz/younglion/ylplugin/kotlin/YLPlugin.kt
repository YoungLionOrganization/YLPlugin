// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

package xyz.younglion.ylplugin.kotlin

import xyz.younglion.ylplugin.Plugin
import xyz.younglion.ylplugin.Presentation
import xyz.younglion.ylplugin.YLPlugin
import java.nio.file.Path
import java.nio.charset.StandardCharsets

/** Uses the Java/JNI handle with deterministic cleanup, including on exceptions. */
fun <T> openPlugin(path: Path, block: (Plugin) -> T): T = YLPlugin.open(path.toString()).use(block)
fun Plugin.readText(resource: String): String = String(read(resource), StandardCharsets.UTF_8)
fun Plugin.isSupported(host: Map<String, Any>): Boolean = check(host)["status"] == "SUPPORTED"

/** Read only the header and public YLSpec frame; no TOC, payload or signature validation. */
fun readMetadata(path: Path): String = YLPlugin.readMetadata(path.toString())

/** Lists descriptors without reading asset bodies; publisher remains unverified. */
fun presentation(path: Path): Map<String, Any?> = YLPlugin.presentation(path.toString())
fun readPresentationAsset(path: Path, id: String): ByteArray = YLPlugin.readPresentationAsset(path.toString(), id)

/** Keeps one native discovery snapshot open for multiple explicit asset reads. */
fun <T> openPresentation(path: Path, block: (Presentation) -> T): T = YLPlugin.openPresentation(path.toString()).use(block)

/** Native encryption capabilities; no package or key is required. */
fun encryptionSuites(): List<Map<String, Any>> = YLPlugin.encryptionSuites()
