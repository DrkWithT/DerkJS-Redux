module;

#include <cstdint>
#include <utility>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

export module runtime.data;

namespace DerkJS::Runtime {
    export struct UndefOpt {};
    export struct NullOpt {};
    export struct NaNOpt {};

    export enum class ValueTag : std::uint8_t {
        undefined,
        null,
        pr_boolean,
        pr_number,
        pr_string,
        object_ref
    };

    export class Value;

    export class PropBase;

    export class ObjectBase;

    export class PropDescriptorBase;

    export class Value {
    private:
        union {
            std::byte dud; // ? for undefined, null
            bool b;
            double d;
            const std::string* sp;
            PropDescriptorBase* dp;
            ObjectBase* op;
        } data;

        ValueTag m_tag;

    public:
        constexpr Value([[maybe_unused]] UndefOpt opt) noexcept;
        constexpr Value([[maybe_unused]] NullOpt opt) noexcept;
        constexpr Value([[maybe_unused]] NaNOpt opt) noexcept;
        constexpr Value(bool arg) noexcept;
        constexpr Value(double arg) noexcept;
        constexpr Value(const std::string* arg) noexcept;
        constexpr Value(PropDescriptorBase* arg) noexcept;
        constexpr Value(ObjectBase* arg) noexcept;

        template <ValueTag Tag>
        [[nodiscard]] constexpr bool has_tag() const noexcept {
            return m_tag == Tag;
        }

        [[nodiscard]] constexpr bool as_boolean() const noexcept {
            return false; // todo
        }

        [[nodiscard]] constexpr double as_number() const noexcept {
            return 0.0; // todo
        }

        [[nodiscard]] constexpr const std::string* as_pr_string() const noexcept {
            return (has_tag<ValueTag::pr_string>())
                ? data.sp
                : nullptr;
        }

        [[nodiscard]] constexpr const PropDescriptor* as_prop_descriptor() const noexcept {
            return nullptr;
        }

        [[nodiscard]] constexpr PropDescriptor* as_prop_descriptor_mut() noexcept {
            return nullptr;
        }

        [[nodiscard]] constexpr const ObjectBase* as_object() const noexcept {
            return (has_tag<ValueTag::object>)
                ? data.op
                : nullptr;
        }

        [[nodiscard]] constexpr ObjectBase* as_object_mut() noexcept {
            return (has_tag<ValueTag::object>)
                ? data.op
                : nullptr;
        }

        explicit constexpr operator bool() const noexcept {
            return false; // todo
        }

        [[nodiscard]] constexpr bool operator==(const Value& other) const noexcept {
            return false; // todo
        }

        [[nodiscard]] constexpr bool equals_loosely(const Value& other) const noexcept {
            return false; // todo
        }

        [[nodiscard]] constexpr bool operator<(const Value& other) const noexcept {
            return false; // todo
        }

        [[nodiscard]] constexpr bool operator>(const Value& other) const noexcept {
            return false; // todo
        }
    };

    class PropBase {
    public:
        enum class PropFlag : std::uint8_t {
            defaulted = 0x0,
            writable = 0x1,
            enumerable = 0x2,
            configurable = 0x4
        };

    private:
        virtual ~PropBase() = default;

        virtual Value get() const noexcept {
            return Value {UndefOpt {}};
        };

        virtual Value set([[maybe_unused]] Value arg) noexcept {}

        virtual bool get_flag([[maybe_unused]] PropFlag flag) const noexcept {
            return false;
        }

        virtual void set_flag([[maybe_unused]] PropFlag flag, [[maybe_unused]] bool arg) noexcept {}
    };

    class PropDescriptorBase {
    public:
        enum class DescFlag : std::uint8_t {
            accessor,
            data,
            generic
        };

        // ! NOTE: ToPropertyDescriptor(Obj) -> Value & FromPropertyDescriptor(Desc) -> ObjectBase* must be implemented later.
        virtual ~PropDescriptorBase() = default;

        virtual Value get() const noexcept {
            return Value {UndefOpt {}};
        };

        virtual Value set([[maybe_unused]] Value arg) noexcept {}

        virtual bool get_flag([[maybe_unused]] PropFlag flag) const noexcept {
            return false;
        }

        virtual void set_flag([[maybe_unused]] PropFlag flag, [[maybe_unused]] bool arg) noexcept {}

        virtual bool get_descriptor_flag([[maybe_unused]] DescFlag flag) const noexcept {
            return false;
        }
    };

    class ObjectBase {
    public:
        virtual ~ObjectBase() = default;

        virtual const ObjectBase* prototype() const noexcept {
            return nullptr;
        };

        virtual ObjectBase* prototype_mut() noexcept {
            return nullptr;
        }

        virtual std::string_view class_name() const noexcept {
            return "Object";
        }

        virtual bool is_extensible() const noexcept {
            return true;
        }

        // ! NOTE: returns property-descriptor OR undefined Value...
        virtual Value get_own_property([[maybe_unused]] const Value& name) const noexcept {
            return Value {UndefOpt {}};
        }

        virtual Value get_own_property_mut([[maybe_unused]] const Value& name) noexcept {
            return Value {UndefOpt {}};
        }
        
        virtual Value get_property([[maybe_unused]] const Value& name) const noexcept {
            return Value {UndefOpt {}};
        }

        virtual Value get_property_mut([[maybe_unused]] const Value& name) noexcept {
            return Value {UndefOpt {}};
        }

        virtual void put_property([[maybe_unused]] const Value& name) noexcept {}

        virtual bool can_put_property([[maybe_unused]] const Value& name) const noexcept {
            return true;
        }

        virtual bool has_property([[maybe_unused]] const Value& name) const noexcept {
            return false;
        }

        virtual bool del_property([[maybe_unused]] const Value& name) noexcept {
            return false;
        }

        // ! FIXME: implement virtual bool def_own_property(const Value& name, const Value& descriptor, bool loudly_fail) { return false; }
    };

    class FunctionBase : public ObjectBase {
    public:
        virtual ~FunctionBase() = default;

        // ? NOTE: for [[HasInstance]]
        virtual bool check_to_instance(void* state, const Value& arg) {
            return false;
        }

        virtual Value call([[maybe_unused]] void* state, int argc) {
            return Value {UndefOpt {}};
        };

        virtual Value construct([[maybe_unused]] void* state, int argc) {
            return Value {UndefOpt {}};
        };

        // ! FIXME: implement virtual methods for target_fn, bound_this, bound_args...
    };
}
