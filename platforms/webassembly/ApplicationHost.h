#pragma once

#include <QApplication>

#include <memory>
#include <string>
#include <vector>

namespace fluent::webassembly::detail {

class ApplicationHost {
public:
    ApplicationHost() = default;
    Q_DISABLE_COPY_MOVE(ApplicationHost)

    QApplication* start(int argc, char** argv)
    {
        if (!m_application) {
            // Qt retains argc by reference and can read argv after main returns to the browser.
            m_count = argc;
            m_arguments.reserve(argc);
            m_pointers.reserve(argc + 1);
            for (int i = 0; i < argc; ++i) {
                m_arguments.emplace_back(argv[i]);
                m_pointers.push_back(m_arguments.back().data());
            }
            m_pointers.push_back(nullptr);
            m_application = std::make_unique<QApplication>(m_count, m_pointers.data());
        }
        return m_application.get();
    }

private:
    int m_count = 0;
    std::vector<std::string> m_arguments;
    std::vector<char*> m_pointers;
    std::unique_ptr<QApplication> m_application;
};

} // namespace fluent::webassembly::detail
