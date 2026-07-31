cmake_minimum_required(VERSION 3.16)

project(EdgeLinkMonitor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(QT_QML_GENERATE_QMLLS_INI ON)

find_package(Qt6 REQUIRED COMPONENTS
        Quick
        Widgets
        Charts
        SerialPort
        Network
        Sql
        SerialBus
)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(appEdgeLinkMonitor
        main.cpp
)

qt_add_qml_module(appEdgeLinkMonitor
        URI EdgeLinkMonitor
        QML_FILES
        Main.qml
        Pages/ProtocolWorkspace.qml
        Pages/SerialDebugPage.qml
        Pages/TcpControlPage.qml
        Pages/UdpDiscoveryPage.qml
        Pages/MonitoringDashboardPage.qml
        Pages/DeviceHmiPage.qml
        Pages/CommunicationEngineeringPage.qml
        Pages/ModbusTcpPage.qml
        Components/NavigationTab.qml
        Components/PrimaryButton.qml
        Components/StatusBadge.qml
        Components/CustomComboBox.qml
        Components/CustomTextField.qml
        Components/MetricCard.qml
        Components/RealtimeTrendChart.qml
        SOURCES
        Backend/SerialManager.h
        Backend/SerialManager.cpp
        Backend/TcpManager.h
        Backend/TcpManager.cpp
        Backend/UdpManager.h
        Backend/UdpManager.cpp
        Backend/TelemetryChartModel.h
        Backend/TelemetryChartModel.cpp
        Backend/TelemetryManager.h
        Backend/TelemetryManager.cpp
        Backend/ModbusTcpManager.h
        Backend/ModbusTcpManager.cpp
)

set_target_properties(appEdgeLinkMonitor PROPERTIES
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
        MACOSX_BUNDLE TRUE
        WIN32_EXECUTABLE TRUE
)

target_include_directories(appEdgeLinkMonitor
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Backend
)

target_link_libraries(appEdgeLinkMonitor
        PRIVATE
        Qt6::Quick
        Qt6::Widgets
        Qt6::Charts
        Qt6::SerialPort
        Qt6::Network
        Qt6::Sql
        Qt6::SerialBus
)

install(TARGETS appEdgeLinkMonitor
        BUNDLE DESTINATION .
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
