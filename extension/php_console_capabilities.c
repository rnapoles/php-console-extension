/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

#include "php_console_capabilities.h"
#include "zend_exceptions.h"
#include "zend_interfaces.h"

zend_class_entry *console_ce_ConsoleCapabilities;

static const char *cap_prop_names[] = {
	"color", "color256", "trueColor", "unicode", "mouse",
	"alternateScreen", "cursor", "textAttributes", "rawMode", NULL
};

ZEND_BEGIN_ARG_INFO_EX(arginfo_capabilities_ctor, 0, 0, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, color, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, color256, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, trueColor, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, unicode, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, mouse, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, alternateScreen, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, cursor, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, textAttributes, IS_FALSE, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, rawMode, IS_FALSE, 0, "false")
ZEND_END_ARG_INFO()

/* Constructor: assigns each promoted readonly property exactly once,
 * which satisfies readonly-property initialization semantics. */
static PHP_METHOD(ConsoleCapabilities, __construct)
{
	(void) return_value;
	bool color = 0, color256 = 0, true_color = 0, unicode = 0, mouse = 0;
	bool alt_screen = 0, cursor = 0, text_attrs = 0, raw_mode = 0;
	zend_object *obj;

	ZEND_PARSE_PARAMETERS_START(0, 9)
		Z_PARAM_OPTIONAL
		Z_PARAM_BOOL(color)
		Z_PARAM_BOOL(color256)
		Z_PARAM_BOOL(true_color)
		Z_PARAM_BOOL(unicode)
		Z_PARAM_BOOL(mouse)
		Z_PARAM_BOOL(alt_screen)
		Z_PARAM_BOOL(cursor)
		Z_PARAM_BOOL(text_attrs)
		Z_PARAM_BOOL(raw_mode)
	ZEND_PARSE_PARAMETERS_END();

	obj = Z_OBJ_P(ZEND_THIS);

	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "color", sizeof("color") - 1, color);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "color256", sizeof("color256") - 1, color256);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "trueColor", sizeof("trueColor") - 1, true_color);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "unicode", sizeof("unicode") - 1, unicode);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "mouse", sizeof("mouse") - 1, mouse);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "alternateScreen", sizeof("alternateScreen") - 1, alt_screen);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "cursor", sizeof("cursor") - 1, cursor);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "textAttributes", sizeof("textAttributes") - 1, text_attrs);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "rawMode", sizeof("rawMode") - 1, raw_mode);
}

static const zend_function_entry console_capabilities_methods[] = {
	PHP_ME(ConsoleCapabilities, __construct, arginfo_capabilities_ctor, ZEND_ACC_PUBLIC)
	PHP_FE_END
};

void php_console_register_capabilities_class(void)
{
	zend_class_entry ce;
	const char **name;

	INIT_CLASS_ENTRY(ce, "ConsoleCapabilities", console_capabilities_methods);
	console_ce_ConsoleCapabilities = zend_register_internal_class(&ce);
	console_ce_ConsoleCapabilities->ce_flags |= ZEND_ACC_FINAL;
#ifdef ZEND_ACC_NOT_SERIALIZABLE
	console_ce_ConsoleCapabilities->ce_flags |= ZEND_ACC_NOT_SERIALIZABLE;
#endif
#ifdef ZEND_ACC_READONLY_CLASS
	console_ce_ConsoleCapabilities->ce_flags |= ZEND_ACC_READONLY_CLASS;
#endif
#ifdef ZEND_ACC_HAS_READONLY_PROPS
	console_ce_ConsoleCapabilities->ce_flags |= ZEND_ACC_HAS_READONLY_PROPS;
#endif

	zval default_value;
	ZVAL_UNDEF(&default_value);

	for (name = cap_prop_names; *name; name++) {
		zend_string *pname = zend_string_init(*name, strlen(*name), 1);
		zend_declare_typed_property(console_ce_ConsoleCapabilities, pname, &default_value, ZEND_ACC_PUBLIC | ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_MASK(MAY_BE_BOOL));
		zend_string_release(pname);
	}
}

zend_object *php_console_capabilities_create(const php_console_caps_t *caps)
{
	static const php_console_caps_t none = {0};
	zend_object *obj = zend_objects_new(console_ce_ConsoleCapabilities);
	object_properties_init(obj, console_ce_ConsoleCapabilities);

	if (caps == NULL) {
		caps = &none;
	}

	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "color", sizeof("color") - 1, caps->color);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "color256", sizeof("color256") - 1, caps->color256);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "trueColor", sizeof("trueColor") - 1, caps->true_color);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "unicode", sizeof("unicode") - 1, caps->unicode);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "mouse", sizeof("mouse") - 1, caps->mouse);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "alternateScreen", sizeof("alternateScreen") - 1, caps->alternate_screen);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "cursor", sizeof("cursor") - 1, caps->cursor);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "textAttributes", sizeof("textAttributes") - 1, caps->text_attributes);
	zend_update_property_bool(console_ce_ConsoleCapabilities, obj, "rawMode", sizeof("rawMode") - 1, caps->raw_mode);

	return obj;
}
