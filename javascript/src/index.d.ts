// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

/// <reference types="node" />
export type Integer = number | bigint;
export type KeyProvider = (id: string) => Uint8Array | null | undefined;
export interface Options { keys?: KeyProvider; trust?: KeyProvider; cancel?: () => boolean; }
export interface Limits { metadata?: Integer; toc?: Integer; records?: Integer; record?: Integer; total?: Integer; ratio?: Integer; }
export type Permission = string[] | {format: 'bitmask'; registry: string; registry_version: string; value: Integer} | {format: 'bytes'; registry: string; registry_version: string; values: number[]};
export interface Resource { path: string; media: string; variant: string; key_id: string; offset: Integer; stored: Integer; size: Integer; compression: number; encryption: number; extraction: number; alignment: number; sha256: string; }
export type EncryptionSuite = 'none' | 'aes-256-gcm' | 'chacha20-poly1305' | 'aes-128-gcm' | 'aes-192-gcm' | 'aes-128-ccm' | 'aes-256-ccm' | 'aes-128-gcm-siv' | 'aes-256-gcm-siv' | 'aes-256-ocb' | 'aes-256-siv' | 'xchacha20-poly1305' | 'aegis-128l' | 'aegis-256' | 'ascon-aead128' | 'aes-256-gcm+chacha20-poly1305' | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15;
export interface EncryptionCapability {id: number; name: string; available: boolean; nonce_bytes: number; tag_bytes: number; payload_overhead: number;}
export function encryptionSuites(): EncryptionCapability[];
export interface Input { path: string; file: string; media?: string; variant?: string; key_id?: string; encryption?: EncryptionSuite; compression?: 0 | 1; extraction?: 0 | 1 | 2; alignment?: number; }
export interface Target { id: string; host: string; api_min: string; api_max: string; entrypoint: string; priority: Integer; fallback: boolean; required_capabilities: string[]; optional_capabilities: string[]; required_permissions: Permission; optional_permissions: Permission; memory: Integer; storage: Integer; }
export interface Entrypoint { id: string; runtime: string; runtime_min: string; runtime_max: string; resource: string; os: string; arch: string; abi: string; }
export interface Host { id: string; api: string; os: string; arch: string; abi?: string; target?: string; runtimes?: Record<string, string>; capabilities?: string[]; permission_formats?: ('strings' | 'bitmask' | 'bytes')[]; permission_registries?: Record<string, string>; grants?: Record<string, Permission>; allow_generic?: boolean; allow_extraction?: boolean; allow_native?: boolean; require_signature?: boolean; memory?: Integer; storage?: Integer; }
export type Status = 'SUPPORTED' | 'UNSUPPORTED' | 'UNKNOWN' | 'NEEDS_RUNTIME' | 'NEEDS_PERMISSION' | 'NEEDS_LICENSE' | 'NEEDS_EXTRACTION' | 'INVALID_SIGNATURE' | 'INVALID_CONTAINER' | 'RESOURCE_LIMIT' | 'UNSUPPORTED_PROFILE';
export interface Check { status: Status; signature_status: string; reasons: string[]; candidates: Record<string, unknown>[]; target?: string; entrypoint?: string; runtime?: string; required_permissions?: Permission; optional_permissions?: Permission; optional_permissions_supported?: boolean; missing_capabilities?: string[]; memory_required?: Integer; storage_required?: Integer; strategy?: 'direct' | 'extracted'; strategy_reason?: string; }
export interface Inspection { container: string; file_size: Integer; signed: boolean; signature_status: string; signing_key_id: string; metadata: string; resources: Resource[]; profile_status: string; profile_error?: string; id?: string; }
export class Package {
  constructor(path: string, limits?: Limits);
  close(): void;
  readonly metadata: string;
  inspect(): Inspection;
  checkPresentationToc(presentationLimits?: PresentationLimits): void;
  readonly targets: Target[];
  readonly entrypoints: Entrypoint[];
  permissionBytes(target: number, options?: {optional?: boolean}): Buffer;
  read(path: string, options?: Options): Buffer;
  readSlice(path: string, offset: Integer, count: Integer, options?: Options): Buffer;
  validate(options?: Options): void;
  verify(trust: KeyProvider, options?: Options): void;
  check(host: Host, options?: Options): Check;
  extract(destination: string, paths?: string[], options?: Options): void;
}
export function create(output: string, manifest: string, resources: Input[], options?: Options): void;
/** Header + YLSpec frame only; does not validate TOC, resources or signature. */
export function readMetadata(path: string, limits?: Limits): string;
export interface PresentationLimits { entries?: Integer; text?: Integer; icon?: Integer; total?: Integer; }
export interface PresentationAsset { id: string; role: string; resource: string; media_type: string; format: string; encoding?: string; offset: Integer; length: Integer; sha256: string; }
export interface PresentationCatalog { version: string; primary: Record<string, string>; assets: PresentationAsset[]; }
export class Presentation {
  constructor(path: string, limits?: Limits, presentationLimits?: PresentationLimits);
  readonly catalog: PresentationDiscovery;
  read(id: string, options?: Options): Buffer;
  close(): void;
}
export interface PresentationDiscovery { scope: 'presentation-catalog'; integrity_status: 'UNVERIFIED'; catalog: PresentationCatalog | null; }
/** Exact metadata read; no publisher authentication or TOC scan. */
export function presentation(path: string, limits?: Limits, presentationLimits?: PresentationLimits, options?: Options): PresentationDiscovery;
/** Reads metadata and the requested asset only; validates its declared hash. */
export function readPresentationAsset(path: string, id: string, limits?: Limits, presentationLimits?: PresentationLimits, options?: Options): Buffer;
export function sign(input: string, output: string, keyId: string, privatePem: Uint8Array, options?: Options): void;
export const version: string;
declare const sdk: {Package: typeof Package; Presentation: typeof Presentation; encryptionSuites: typeof encryptionSuites; create: typeof create; sign: typeof sign; readMetadata: typeof readMetadata; presentation: typeof presentation; readPresentationAsset: typeof readPresentationAsset; version: string};
export default sdk;
