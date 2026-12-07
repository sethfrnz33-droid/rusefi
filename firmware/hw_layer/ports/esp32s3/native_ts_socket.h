#pragma once
// Explicit offline TS transport, no production actuation or calibration writes.
// The connected socket is owned (and closed) by nativeTsServeSocket.
void nativeTsServeSocket(int connectedSocket);
// Reuse the earlier rusEFI-S3 bench AP setup. Must be called only by a board
// owner that has initialized and validated the offline engine configuration.
void nativeTsStartWifiAudit();
