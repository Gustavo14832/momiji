// Room and native boundary types for testing the production display host models on a JVM.
package com.metallic.chiaki.common

data class ManualHost(val id: Long, val host: String)
data class Target(val isPS5: Boolean)
data class RegisteredHost(val serverNickname: String?, val serverMac: String, val target: Target)
