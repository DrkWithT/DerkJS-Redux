module;

#include <utility>
#include <memory>
#include <string>
#include <vector>
#include <map>

export module runtime.object_handling;

export import runtime.data;

namespace DerkJS::Runtime {
    export class StringPool {
    public:
        static constexpr std::size_t default_cells = 256;
        static constexpr auto string_cost = sizeof(std::string);
        static constexpr std::int32_t dud_id = -1;

    private:
        std::map<std::string_view, int> m_census;
        std::vector<std::string> m_items;
        std::vector<std::int32_t> m_vacants;
        std::size_t m_cost;
        std::size_t m_threshold;
        std::int32_t m_next_id;
        std::int32_t m_tenured_id;

        [[nodiscard]] constexpr std::int32_t generate_id() {
            std::int32_t next_id = dud_id;

            if (m_vacants.empty() && static_cast<std::size_t>(m_next_id) < m_items.size()) {
                next_id = m_next_id;
                m_next_id++;
            } else if (!m_vacants.empty()) {
                next_id = m_vacants.back();
                m_vacants.pop_back();
            }

            return next_id;
        }

    public:
        explicit StringPool(std::size_t cells)
        : m_census {}, m_items {}, m_vacants {}, m_cost {0}, m_threshold {(string_cost * cells * 2) / 3}, m_next_id {0}, m_tenured_id {0} {
            m_items.reserve(cells);
            m_items.resize(cells);
        }

        [[nodiscard]] constexpr bool is_ripe() const noexcept {
            return m_cost > m_threshold;
        }

        constexpr void tenure_population() noexcept {
            m_tenured_id = m_next_id;
        }

        [[nodiscard]] constexpr const std::string* get(std::int32_t id) const noexcept {
            if (id < 0 || id >= m_next_id) {
                return nullptr;
            }

            return m_items.data() + id;
        }

        [[nodiscard]] constexpr std::string* get(std::int32_t id) noexcept {
            if (id < 0 || id >= m_next_id) {
                return nullptr;
            }

            return m_items.data() + id;
        }

        [[nodiscard]] std::int32_t store(std::string s) noexcept {
            if (m_census.contains(s)) {
                return m_census.at(s);
            }
            
            auto new_id = generate_id();

            if (new_id != dud_id) {
                m_items[new_id] = std::move(s);
                m_census.insert_or_assign(s, new_id);
                m_cost += string_cost;
                return new_id;
            } else {
                return dud_id;
            }
        }

        [[nodiscard]] bool erase(std::int32_t id) noexcept {
            if (id < m_tenured_id || id >= m_next_id) {
                return false;
            }

            m_items[id].clear();
            m_cost -= string_cost;

            return true;
        }
    };

    export class ObjectHeap {
    public:
        static constexpr std::size_t default_cells = 512;
        static constexpr std::size_t object_cost = 72;
        static constexpr std::int32_t dud_id = -1;

    private:
        std::vector<std::unique_ptr<ObjectBase>> m_items;
        std::vector<std::int32_t> m_vacants;
        std::size_t m_cost;
        std::size_t m_threshold;
        std::int32_t m_next_id;
        std::int32_t m_tenured_id;

        [[nodiscard]] constexpr std::int32_t generate_id() {
            std::int32_t next_id = dud_id;

            if (m_vacants.empty() && static_cast<std::size_t>(m_next_id) < m_items.size()) {
                next_id = m_next_id;
                m_next_id++;
            } else if (!m_vacants.empty()) {
                next_id = m_vacants.back();
                m_vacants.pop_back();
            }

            return next_id;
        }

    public:
        explicit ObjectHeap(std::size_t cells)
        : m_items {}, m_vacants {}, m_cost {0}, m_threshold {(object_cost * cells * 2) / 3}, m_next_id {0}, m_tenured_id {0} {
            m_items.reserve(cells);
            m_items.resize(cells);
        }

        [[nodiscard]] constexpr bool is_ripe() const noexcept {
            return m_cost > m_threshold;
        }

        constexpr void tenure_population() noexcept {
            m_tenured_id = m_next_id;
        }

        [[nodiscard]] constexpr const std::string* get(std::int32_t id) const noexcept {
            if (id < 0 || id >= m_next_id) {
                return nullptr;
            }

            return m_items.data() + id;
        }

        [[nodiscard]] constexpr std::string* get(std::int32_t id) noexcept {
            if (id < 0 || id >= m_next_id) {
                return nullptr;
            }

            return m_items.data() + id;
        }

        [[nodiscard]] std::int32_t store(std::unique_ptr<ObjectBase> s) noexcept {
            auto new_id = generate_id();

            if (new_id != dud_id) {
                m_items[new_id] = std::move(s);
                m_cost += object_cost;
                return new_id;
            } else {
                return dud_id;
            }
        }

        [[nodiscard]] bool erase(std::int32_t id) noexcept {
            if (id < m_tenured_id || id >= m_next_id) {
                return false;
            }

            m_items[id] = {};
            m_cost -= object_cost;

            return true;
        }
    };
}
