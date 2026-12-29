/*
 * xdesk web client
 * Protocol v1 (include/xdesk/net/Protocol.hpp): text frames = JSON control {"t": ...}, binary frames = [u8 type][payload]
 * big endian. Served by the host itself (same origin), no external resource (CSP default-src 'self')
*/
"use strict";

// ---------------------------------------------------------------- //
// Constants

const PROTOCOL = 1;
const BIN = {Frame: 0x10, FrameAck: 0x11, Cursor: 0x12, Video: 0x13, CursorShape: 0x14, MouseMove: 0x20, MouseButton: 0x21, MouseWheel: 0x22, Key: 0x23, Text: 0x24, TermData: 0x31, TermPacked: 0x32};
const TILE = {Jpeg: 1, Solid: 2, Palette: 3, Copy: 4};
const PALETTE = typeof DecompressionStream === "function"; // lossless palette tiles (text / ui) need the zlib inflater of the browser
const VIDEO_WAIT = 150; // ms a decoder may hold a video frame before it is flushed out (the next move then starts from a key frame)
const STORAGE = "xdesk";
const UA = navigator.userAgent;
const IN_APP = /xdesk-app\//.test(UA);
const KIND = IN_APP ? "apk" : "web";
const LONG_PRESS = 550; // ms before a still finger becomes a right click
const TAP_SLOP = 10; // px a tap may move
const TAP_TIME = 450; // ms a tap may last
const DOUBLE_TAP = 350; // ms between two taps of a double tap (trackpad: tap then slide = drag)
const DOUBLE_SLOP = 32; // px between two taps of a double tap (direct: the second one clicks on the first point)
const MAX_ZOOM = 6; // pinch zoom of the screen
const TILE_SIZE = 64; // XDESK_TILE_SIZE: frames may complete out of order, each tile keeps the id of the frame that drew it
const LANE_MAX = 4; // sockets of the video at most (the main one included)
const LANE_RETIRE = 3000; // ms a socket no longer wanted keeps its frames in flight
const RETRY_MAX = 40; // tries after a lost connection before giving up (about ten minutes)
const RETRY_WAIT_MAX = 15; // seconds between two of them at most
const SILENCE_MS = 15000; // nothing from the host for this long: the link is dead
