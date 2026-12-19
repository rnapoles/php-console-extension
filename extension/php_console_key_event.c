/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

#include "php_console_key_event.h"
#include "php_console_enums.h"
#include "zend_exceptions.h"

zend_class_entry *console_ce_KeyEvent;

ZEND_BEGIN_ARG_INFO_EX(arginfo_key_event_ctor, 0, 0, 0)
	ZEND_ARG_OBJ_INFO_WITH_DEFAULT_VALUE(0, key, Key, 1, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, char, IS_STRING, 1, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, ctrl, _IS_BOOL, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, alt, _IS_BOOL, 0, "false")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, shift, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

/* Assigns every (readonly) property exactly once. `key` and `ch` may be NULL. */
static void key_event_init(zend_object *obj, zend_object *key, const char *ch, size_t ch_len,
	bool ctrl, bool alt, bool shift)
{
	zval zv;

	if (key) {
		ZVAL_OBJ_COPY(&zv, key);
		zend_update_property(console_ce_KeyEvent, obj, "key", sizeof("key") - 1, &zv);
		zval_ptr_dtor(&zv);
	} else {
		zend_update_property_null(console_ce_KeyEvent, obj, "key", sizeof("key") - 1);
	}

	if (ch) {
		zend_update_property_stringl(console_ce_KeyEvent, obj, "char", sizeof("char") - 1, ch, ch_len);
	} else {
		zend_update_property_null(console_ce_KeyEvent, obj, "char", sizeof("char") - 1);
	}

	zend_update_property_bool(console_ce_KeyEvent, obj, "ctrl", sizeof("ctrl") - 1, ctrl);
	zend_update_property_bool(console_ce_KeyEvent, obj, "alt", sizeof("alt") - 1, alt);
	zend_update_property_bool(console_ce_KeyEvent, obj, "shift", sizeof("shift") - 1, shift);
}

static PHP_METHOD(KeyEvent, __construct)
{
	zend_object *key = NULL;
	zend_string *ch = NULL;
	bool ctrl = 0, alt = 0, shift = 0;

	ZEND_PARSE_PARAMETERS_START(0, 5)
		Z_PARAM_OPTIONAL
		Z_PARAM_OBJ_OF_CLASS_OR_NULL(key, console_ce_Key)
		Z_PARAM_STR_OR_NULL(ch)
		Z_PARAM_BOOL(ctrl)
		Z_PARAM_BOOL(alt)
		Z_PARAM_BOOL(shift)
	ZEND_PARSE_PARAMETERS_END();

	key_event_init(Z_OBJ_P(ZEND_THIS), key,
		ch ? ZSTR_VAL(ch) : NULL, ch ? ZSTR_LEN(ch) : 0, ctrl, alt, shift);
}

static const zend_function_entry console_key_event_methods[] = {
	PHP_ME(KeyEvent, __construct, arginfo_key_event_ctor, ZEND_ACC_PUBLIC)
	PHP_FE_END
};

void php_console_register_key_event_class(void)
{
	static const struct { const char *name; uint32_t type; } props[] = {
		{ "key",   MAY_BE_OBJECT | MAY_BE_NULL },
		{ "char",  MAY_BE_STRING | MAY_BE_NULL },
		{ "ctrl",  MAY_BE_BOOL },
		{ "alt",   MAY_BE_BOOL },
		{ "shift", MAY_BE_BOOL },
	};
	zend_class_entry ce;
	zval default_value;
	size_t i;

	INIT_CLASS_ENTRY(ce, "KeyEvent", console_key_event_methods);
	console_ce_KeyEvent = zend_register_internal_class(&ce);
	console_ce_KeyEvent->ce_flags |= ZEND_ACC_FINAL;
#ifdef ZEND_ACC_NOT_SERIALIZABLE
	console_ce_KeyEvent->ce_flags |= ZEND_ACC_NOT_SERIALIZABLE;
#endif
#ifdef ZEND_ACC_READONLY_CLASS
	console_ce_KeyEvent->ce_flags |= ZEND_ACC_READONLY_CLASS;
#endif
#ifdef ZEND_ACC_HAS_READONLY_PROPS
	console_ce_KeyEvent->ce_flags |= ZEND_ACC_HAS_READONLY_PROPS;
#endif

	ZVAL_UNDEF(&default_value);
	for (i = 0; i < sizeof(props) / sizeof(props[0]); i++) {
		zend_string *pname = zend_string_init(props[i].name, strlen(props[i].name), 1);
		zend_declare_typed_property(console_ce_KeyEvent, pname, &default_value,
			ZEND_ACC_PUBLIC | ZEND_ACC_READONLY, NULL,
			(zend_type) ZEND_TYPE_INIT_MASK(props[i].type));
		zend_string_release(pname);
	}
}

/* Encodes a Unicode codepoint as UTF-8; invalid values become U+FFFD. */
static size_t key_event_utf8(zend_long cp, char *out)
{
	if (cp < 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
		cp = 0xFFFD;
	}
	if (cp < 0x80) {
		out[0] = (char) cp;
		return 1;
	}
	if (cp < 0x800) {
		out[0] = (char) (0xC0 | (cp >> 6));
		out[1] = (char) (0x80 | (cp & 0x3F));
		return 2;
	}
	if (cp < 0x10000) {
		out[0] = (char) (0xE0 | (cp >> 12));
		out[1] = (char) (0x80 | ((cp >> 6) & 0x3F));
		out[2] = (char) (0x80 | (cp & 0x3F));
		return 3;
	}
	out[0] = (char) (0xF0 | (cp >> 18));
	out[1] = (char) (0x80 | ((cp >> 12) & 0x3F));
	out[2] = (char) (0x80 | ((cp >> 6) & 0x3F));
	out[3] = (char) (0x80 | (cp & 0x3F));
	return 4;
}

zend_object *php_console_key_event_create(const console_key_event_t *ev)
{
	zend_object *obj = zend_objects_new(console_ce_KeyEvent);
	zend_object *key = NULL;
	char buf[4];
	size_t len = 0;

	object_properties_init(obj, console_ce_KeyEvent);

	if (ev->codepoint >= 0) {
		len = key_event_utf8(ev->codepoint, buf);
	}
	/* Printable characters carry no Key; anything else gets a Key case
	 * (Key::UNKNOWN for unrecognized input). */
	if (!(ev->codepoint >= 0 && ev->key == CONSOLE_KEY_UNKNOWN)) {
		key = php_console_key_case((console_key_id) ev->key);
	}

	key_event_init(obj, key, len ? buf : NULL, len, ev->ctrl, ev->alt, ev->shift);
	return obj;
}
