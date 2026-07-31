#ifndef DRAWABLE_HPP
#define DRAWABLE_HPP

#include <concepts>
#include <optional>
#include <string_view>
#include <variant>
#include <istream>
#include <ostream>

template <class T>
concept Drawable = requires(const T& t) {
  { T::name } -> std::convertible_to<std::string_view>;
  { t.draw() } -> std::same_as<void>;
};

template <class T>
concept Serializable = requires(const T& t, std::ostream& os) {
  { t.serialize(os) } -> std::same_as<void>;
};

template <class T>
concept Deserializable = requires(std::istream& is) {
  { T::deserialize(is) } -> std::same_as<T>;
};

template <Drawable... Ds>
class StaticDrawable {
  using Variant = std::variant<Ds...>;
  Variant v;

public:
  constexpr StaticDrawable() = default;

  template <Drawable D>
    requires(!std::same_as<std::remove_cvref_t<D>, StaticDrawable>) &&
    (std::same_as<std::remove_cvref_t<D>, Ds> || ...)
  constexpr StaticDrawable(D&& d) : v(std::forward<D>(d)) {}

  template <Drawable D, class... Args>
    requires std::constructible_from<D, Args...> &&
    (std::same_as<std::remove_cvref_t<D>, Ds> || ...)
  explicit constexpr StaticDrawable(std::in_place_type_t<D>, Args&&... args) :
    v(std::in_place_type<D>, std::forward<Args>(args)...) {}

  constexpr std::string_view name() const {
    return std::visit([](auto&& t) -> std::string_view { return t.name; }, v);
  }

  void draw() const {
    std::visit([](auto&& t) { t.draw(); }, v);
  }

  float bounding_radius() const {
    return std::visit([](auto&& t) { return t.bounding_radius(); }, v);
  }

  void serialize(std::ostream& os) const
    requires(Serializable<Ds> && ...)
  {
    std::visit([&](auto&& t) { (os << t.name << ' '), t.serialize(os); }, v);
  }

  static std::optional<StaticDrawable> deserialize(std::istream& is)
    requires(Deserializable<Ds> && ...)
  {
    std::string name;
    is >> name;

    return
      [&]<std::size_t I = 0>(this auto&& rec) -> std::optional<StaticDrawable> {
        using D = std::variant_alternative_t<I, Variant>;

        if (name == D::name)
          return D::deserialize(is);
        else if constexpr (I + 1 < std::variant_size_v<Variant>)
          return rec.template operator()<I + 1>();
        return std::nullopt;
      }();
  }
};

#endif
