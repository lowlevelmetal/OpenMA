# ma_nal: Day 1's network abstraction layer ported (transport, messaging, lobby), namespace ma::nal. Sources are
# found by globbing (cmake/PortModules.cmake): each unit of the port adds files under its own directory.
openma_port_module(nal LINKS core moe OPTIONAL_LINKS net)
