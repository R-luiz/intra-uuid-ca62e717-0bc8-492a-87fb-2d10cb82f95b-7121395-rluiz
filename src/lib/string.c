#include "string.h"

/* Fill the first 'n' bytes of 'dest' with the byte value 'c'.
   Returns dest, or NULL if dest is NULL. */
void *k_memset(void *dest, int c, size_t n)
{
    uint8_t *Ptr;
    size_t  I;

    if (dest == NULL)
    {
        return (NULL);
    }
    Ptr = (uint8_t *)dest;
    I = 0;
    while (I < n)
    {
        Ptr[I] = (uint8_t)c;
        I++;
    }
    return (dest);
}

/* Copy 'n' bytes from 'src' to 'dest'.  The regions must not overlap;
   use k_memmove if they might. Returns dest, or NULL on NULL input. */
void *k_memcpy(void *dest, const void *src, size_t n)
{
    uint8_t         *Dest;
    const uint8_t   *Src;
    size_t          I;

    if (dest == NULL || src == NULL)
    {
        return (NULL);
    }
    Dest = (uint8_t *)dest;
    Src = (const uint8_t *)src;
    I = 0;
    while (I < n)
    {
        Dest[I] = Src[I];
        I++;
    }
    return (dest);
}

/* Copy 'n' bytes from 'src' to 'dest', handling overlapping regions safely.
   Copies forward when dest < src, backward when dest > src. */
void *k_memmove(void *dest, const void *src, size_t n)
{
    uint8_t         *Dest;
    const uint8_t   *Src;
    size_t          I;

    if (dest == NULL || src == NULL)
    {
        return (NULL);
    }
    Dest = (uint8_t *)dest;
    Src = (const uint8_t *)src;
    if (Dest < Src)
    {
        I = 0; // Non-overlapping or dest comes first — copy low to high
        while (I < n)
        {
            Dest[I] = Src[I];
            I++;
        }
    }
    else if (Dest > Src)
    {
        I = n; // dest comes after src — copy high to low to avoid clobbering
        while (I > 0)
        {
            I--;
            Dest[I] = Src[I];
        }
    }
    return (dest);
}

/* Compare 'n' bytes from s1 and s2.
   Returns 0 if equal, positive if s1 > s2, negative if s1 < s2.
   Returns 0 if either pointer is NULL. */
int k_memcmp(const void *s1, const void *s2, size_t n)
{
    const uint8_t   *P1;
    const uint8_t   *P2;
    size_t          I;

    if (s1 == NULL || s2 == NULL)
    {
        return (0);
    }
    P1 = (const uint8_t *)s1;
    P2 = (const uint8_t *)s2;
    I = 0;
    while (I < n)
    {
        if (P1[I] != P2[I])
        {
            return (P1[I] - P2[I]); // First differing byte determines the result
        }
        I++;
    }
    return (0);
}

/* Return the number of characters in 'str' before the null terminator.
   Returns 0 if str is NULL. */
size_t k_strlen(const char *str)
{
    size_t Len;

    if (str == NULL)
    {
        return (0);
    }
    Len = 0;
    while (str[Len] != '\0')
    {
        Len++;
    }
    return (Len);
}

/* Compare two null-terminated strings lexicographically.
   Returns 0 if equal, positive if s1 > s2, negative if s1 < s2.
   Returns 0 if either pointer is NULL. */
int k_strcmp(const char *s1, const char *s2)
{
    size_t I;

    if (s1 == NULL || s2 == NULL)
    {
        return (0);
    }
    I = 0;
    while (s1[I] != '\0' && s2[I] != '\0')
    {
        if (s1[I] != s2[I])
        {
            return ((uint8_t)s1[I] - (uint8_t)s2[I]);
        }
        I++;
    }
    return ((uint8_t)s1[I] - (uint8_t)s2[I]); // Handle different lengths
}

/* Compare up to 'n' characters of two strings.
   Stops at the first difference, at a null terminator, or after n characters.
   Returns 0 if either pointer is NULL or n is 0. */
int k_strncmp(const char *s1, const char *s2, size_t n)
{
    size_t I;

    if (s1 == NULL || s2 == NULL || n == 0)
    {
        return (0);
    }
    I = 0;
    while (I < n && s1[I] != '\0' && s2[I] != '\0')
    {
        if (s1[I] != s2[I])
        {
            return ((uint8_t)s1[I] - (uint8_t)s2[I]);
        }
        I++;
    }
    if (I < n) // Loop ended early at a null — compare the terminators
    {
        return ((uint8_t)s1[I] - (uint8_t)s2[I]);
    }
    return (0);
}

/* Copy src into dest including the null terminator.
   Returns dest, or NULL if either pointer is NULL. */
char *k_strcpy(char *dest, const char *src)
{
    size_t I;

    if (dest == NULL || src == NULL)
    {
        return (NULL);
    }
    I = 0;
    while (src[I] != '\0')
    {
        dest[I] = src[I];
        I++;
    }
    dest[I] = '\0';
    return (dest);
}

/* Copy at most 'n' characters from src into dest.
   If src is shorter than n the remaining bytes of dest are zero-padded.
   dest is NOT null-terminated if src is n characters or more. */
char *k_strncpy(char *dest, const char *src, size_t n)
{
    size_t I;

    if (dest == NULL || src == NULL)
    {
        return (NULL);
    }
    I = 0;
    while (I < n && src[I] != '\0')
    {
        dest[I] = src[I];
        I++;
    }
    while (I < n) // Zero-pad the remainder
    {
        dest[I] = '\0';
        I++;
    }
    return (dest);
}

/* Convert signed integer 'value' to a null-terminated string in the given base
   (2-16) and write it into 'buffer'.  Negative values are only handled in
   base 10.  Uses a reversed-digit trick: build digits low-to-high in a
   temporary array, then copy them in reverse to produce the correct order. */
void k_itoa(int32_t value, char *buffer, int base)
{
    static const char   digits[] = "0123456789ABCDEF";
    char                DigitBuf[33]; // 32 digits max (binary) + null
    int                 I;
    int                 J;
    int                 IsNegative;
    uint32_t            AbsValue;

    if (buffer == NULL || base < 2 || base > 16)
    {
        return;
    }
    IsNegative = 0;
    if (value < 0 && base == 10)
    {
        IsNegative = 1;
        // Two's-complement safe negation avoids undefined behaviour on INT32_MIN
        AbsValue = (uint32_t)(-(value + 1)) + 1;
    }
    else
    {
        AbsValue = (uint32_t)value;
    }
    I = 0;
    if (AbsValue == 0)
    {
        DigitBuf[I] = '0'; // Special case: represent zero as a single '0'
        I++;
    }
    while (AbsValue > 0 && I < 32) // Extract digits least-significant first
    {
        DigitBuf[I] = digits[AbsValue % (uint32_t)base];
        AbsValue = AbsValue / (uint32_t)base;
        I++;
    }
    J = 0;
    if (IsNegative)
    {
        buffer[J] = '-';
        J++;
    }
    while (I > 0) // Copy digits in reverse to get most-significant first
    {
        I--;
        buffer[J] = DigitBuf[I];
        J++;
    }
    buffer[J] = '\0';
}

/* Convert unsigned integer 'value' to a null-terminated string in the given
   base (2-16) and write it into 'buffer'.  Same reversed-digit approach as
   k_itoa but without sign handling. */
void k_utoa(uint32_t value, char *buffer, int base)
{
    static const char   digits[] = "0123456789ABCDEF";
    char                DigitBuf[33];
    int                 I;
    int                 J;

    if (buffer == NULL || base < 2 || base > 16)
    {
        return;
    }
    I = 0;
    if (value == 0)
    {
        DigitBuf[I] = '0';
        I++;
    }
    while (value > 0 && I < 32)
    {
        DigitBuf[I] = digits[value % (uint32_t)base];
        value = value / (uint32_t)base;
        I++;
    }
    J = 0;
    while (I > 0)
    {
        I--;
        buffer[J] = DigitBuf[I];
        J++;
    }
    buffer[J] = '\0';
}
